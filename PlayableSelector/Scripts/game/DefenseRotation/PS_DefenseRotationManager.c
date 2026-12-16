[ComponentEditorProps(category: "GameScripted/GameMode/Components", description: "Defense Rotation: the faction that was outnumbered last round stays locked for its own players", color: "0 0 255 255", icon: HYBRID_COMPONENT_ICON)]
class PS_DefenseRotationManagerClass : SCR_BaseGameModeComponentClass
{
};

/**
 * @brief Keeps track of the faction that defended in the previous round and locks its own players out of it.
 * @note Toggles live on PS_GameModeCoop (category "Reforger Lobby") and are pulled in Initialize_S, so a game
 *       mode without this component attached simply never locks anything. QuickTvT's own DefendFlag prototype
 *       is gated off while the lobby toggle is on.
 */
class PS_DefenseRotationManager : SCR_BaseGameModeComponent
{
	static const string PS_DEFENSE_ROTATION_FILE = "$profile:PS_DefenseRotation.json";

	// One-way for the round: true once the cooldown elapsed, or immediately when no cooldown is configured.
	// The deadline itself is never replicated: GetGame().GetTime() is per-machine (why QTvT's cooldown died).
	[RplProp()]
	protected bool m_bUnlocked;

	protected bool m_bEnabled;
	protected int m_iCooldownMs;

	// Server-only truth; each locked client receives it through an owner RPC instead of replication.
	protected FactionKey m_sFactionKey;

	// Server-only roster: identity GUID of every player slotted in the last snapshot faction.
	protected ref map<string, bool> m_mGuids = new map<string, bool>();

	protected PS_GameModeCoop m_GameModeCoop;
	protected static PS_DefenseRotationManager s_Instance;

	//------------------------------------------------------------------------------------------------
	static PS_DefenseRotationManager GetInstance()
	{
		return s_Instance;
	}

	//------------------------------------------------------------------------------------------------
	bool IsEnabled()
	{
		return m_bEnabled;
	}

	//------------------------------------------------------------------------------------------------
	bool IsUnlocked()
	{
		return m_bUnlocked;
	}

	//------------------------------------------------------------------------------------------------
	int GetCooldownMs()
	{
		return m_iCooldownMs;
	}

	//------------------------------------------------------------------------------------------------
	FactionKey GetFactionKey()
	{
		return m_sFactionKey;
	}

	//------------------------------------------------------------------------------------------------
	override void OnPostInit(IEntity owner)
	{
		super.OnPostInit(owner);

		s_Instance = this;
		m_GameModeCoop = PS_GameModeCoop.Cast(owner);
	}

	//------------------------------------------------------------------------------------------------
	override void OnDelete(IEntity owner)
	{
		CancelTimer();

		if (s_Instance == this)
			s_Instance = null;

		super.OnDelete(owner);
	}

	//------------------------------------------------------------------------------------------------
	// Round start on the server: adopt the game mode toggles and restore the roster of the previous round.
	void Initialize_S(PS_GameModeCoop gameMode)
	{
		if (!Replication.IsServer() || !gameMode)
			return;

		m_GameModeCoop = gameMode;
		m_bEnabled = gameMode.IsDefenseRotationEnabled();
		m_iCooldownMs = gameMode.GetDefenseRotationCooldownMs();
		if (!m_bEnabled)
			return;

		Load();
	}

	//------------------------------------------------------------------------------------------------
	// Live toggle from the Game Master panel: adopt the game mode values without waiting for the next round.
	void ApplyToggles_S(PS_GameModeCoop gameMode)
	{
		if (!Replication.IsServer() || !gameMode)
			return;

		bool wasEnabled = m_bEnabled;
		m_GameModeCoop = gameMode;
		m_bEnabled = gameMode.IsDefenseRotationEnabled();
		m_iCooldownMs = gameMode.GetDefenseRotationCooldownMs();

		if (!m_bEnabled)
		{
			if (wasEnabled)
			{
				CancelTimer();
				PushUnlockToPlayers();
				PrintFormat("[PS_DefenseRotation] DISABLED live faction=%1", m_sFactionKey);
			}
			return;
		}

		if (!wasEnabled)
		{
			Load();
			if (gameMode.GetState() == SCR_EGameModeState.SLOTSELECTION)
				ArmCooldown_S();
			else
				PushToPlayers();
			PrintFormat("[PS_DefenseRotation] ENABLED live faction=%1 locked=%2", m_sFactionKey, m_mGuids.Count());
			return;
		}

		// Still enabled: a changed cooldown restarts the window while the lock is armed.
		if (!m_bUnlocked && gameMode.GetState() == SCR_EGameModeState.SLOTSELECTION)
		{
			CancelTimer();
			ArmCooldown_S();
		}
	}

	//------------------------------------------------------------------------------------------------
	void PushUnlockToPlayers()
	{
		if (!Replication.IsServer())
			return;

		PlayerManager playerManager = GetGame().GetPlayerManager();
		if (!playerManager)
			return;

		array<int> playerIds = new array<int>();
		playerManager.GetPlayers(playerIds);
		foreach (int playerId : playerIds)
		{
			PlayerController playerController = playerManager.GetPlayerController(playerId);
			if (!playerController)
				continue;

			PS_PlayableControllerComponent playableController = PS_PlayableControllerComponent.Cast(
				playerController.FindComponent(PS_PlayableControllerComponent));
			if (!playableController)
				continue;

			playableController.SetDefenseRotationState_S(playerId, false, m_sFactionKey);
		}
	}

	//------------------------------------------------------------------------------------------------
	// Round end (BRIEFING -> GAME): the faction with strictly fewest slotted players becomes the locked one.
	void Snapshot_S()
	{
		if (!Replication.IsServer() || !m_bEnabled)
			return;

		PS_PlayableManager playableManager = PS_PlayableManager.GetInstance();
		if (!playableManager)
			return;

		array<PS_PlayableContainer> playableComponents = playableManager.GetPlayablesSorted();
		map<FactionKey, int> counts = new map<FactionKey, int>();
		foreach (PS_PlayableContainer playable : playableComponents)
		{
			if (playableManager.GetPlayerByPlayable(playable.GetRplId()) <= 0)
				continue;

			FactionKey factionKey = playable.GetFactionKey();
			if (factionKey == "")
				continue;

			if (!counts.Contains(factionKey))
				counts[factionKey] = 0;
			counts[factionKey] = counts[factionKey] + 1;
		}

		if (counts.Count() < 2)
		{
			PrintFormat("[PS_DefenseRotation] SNAPSHOT skipped: %1 playing faction(s)", counts.Count());
			return;
		}

		int lowest = -1;
		FactionKey minorityKey = "";
		bool tie = false;
		foreach (FactionKey factionKey, int count : counts)
		{
			if (lowest < 0 || count < lowest)
			{
				lowest = count;
				minorityKey = factionKey;
				tie = false;
			}
			else if (count == lowest)
				tie = true;
		}

		if (tie)
		{
			Print("[PS_DefenseRotation] SNAPSHOT skipped: factions tied by player count");
			return;
		}

		m_sFactionKey = minorityKey;
		m_mGuids.Clear();
		foreach (PS_PlayableContainer playable : playableComponents)
		{
			int playerId = playableManager.GetPlayerByPlayable(playable.GetRplId());
			if (playerId <= 0 || playable.GetFactionKey() != minorityKey)
				continue;

			string guid = GetGame().GetBackendApi().GetPlayerIdentityId(playerId);
			if (guid == "")
				continue;

			m_mGuids[guid] = true;
		}

		Save();
		PushToPlayers();
		PrintFormat("[PS_DefenseRotation] SNAPSHOT faction=%1 locked=%2", minorityKey, m_mGuids.Count());
	}

	//------------------------------------------------------------------------------------------------
	// Slot stage opens: start the cooldown window. QuickTvT drives its own stage timer, so the
	// stage-fit warning below only covers the built-in Lobby stage timer.
	void ArmCooldown_S()
	{
		if (!Replication.IsServer() || !m_bEnabled)
			return;

		m_bUnlocked = false;
		if (m_iCooldownMs <= 0)
			m_bUnlocked = true;
		else
			GetGame().GetCallqueue().CallLater(Unlock_S, m_iCooldownMs, false);

		Replication.BumpMe();

		if (m_GameModeCoop)
		{
			int stageMs = m_GameModeCoop.GetStageTimerDurationMs(SCR_EGameModeState.SLOTSELECTION);
			if (m_GameModeCoop.IsStageTimerEnabled() && stageMs > 0 && m_iCooldownMs >= stageMs)
				PrintFormat("[PS_DefenseRotation] WARNING: cooldown %1ms is not shorter than the SLOTSELECTION stage (%2ms), the lock never lifts this round",
					m_iCooldownMs, stageMs);
		}

		PushToPlayers();
		PrintFormat("[PS_DefenseRotation] ARM cooldown=%1ms faction=%2", m_iCooldownMs, m_sFactionKey);
	}

	//------------------------------------------------------------------------------------------------
	void Unlock_S()
	{
		if (!Replication.IsServer() || m_bUnlocked)
			return;

		m_bUnlocked = true;
		Replication.BumpMe();
		PushToPlayers();
		PrintFormat("[PS_DefenseRotation] UNLOCK after %1ms faction=%2", m_iCooldownMs, m_sFactionKey);
	}

	//------------------------------------------------------------------------------------------------
	// FIX (TIMER LEAK): the callqueue survives the game mode entity, so the pending unlock must be dropped.
	void CancelTimer()
	{
		if (GetGame() && GetGame().GetCallqueue())
			GetGame().GetCallqueue().Remove(Unlock_S);
	}

	//------------------------------------------------------------------------------------------------
	bool AllowsJoin_S(int playerId, FactionKey factionKey)
	{
		if (!Replication.IsServer() || !m_bEnabled)
			return true;
		if (m_bUnlocked || m_sFactionKey == "")
			return true;
		if (factionKey != m_sFactionKey)
			return true;

		string guid = GetGame().GetBackendApi().GetPlayerIdentityId(playerId);
		if (guid == "" || !m_mGuids.Contains(guid))
			return true;

		return false;
	}

	//------------------------------------------------------------------------------------------------
	void PushToPlayers()
	{
		if (!Replication.IsServer())
			return;

		PlayerManager playerManager = GetGame().GetPlayerManager();
		if (!playerManager)
			return;

		array<int> playerIds = new array<int>();
		playerManager.GetPlayers(playerIds);
		foreach (int playerId : playerIds)
			PushToPlayer_S(playerId);
	}

	//------------------------------------------------------------------------------------------------
	void PushToPlayer_S(int playerId)
	{
		if (!Replication.IsServer() || !m_bEnabled)
			return;

		PlayerManager playerManager = GetGame().GetPlayerManager();
		if (!playerManager)
			return;

		PlayerController playerController = playerManager.GetPlayerController(playerId);
		if (!playerController)
			return;

		PS_PlayableControllerComponent playableController = PS_PlayableControllerComponent.Cast(
			playerController.FindComponent(PS_PlayableControllerComponent));
		if (!playableController)
			return;

		bool locked = false;
		if (!m_bUnlocked && m_sFactionKey != "")
		{
			string guid = GetGame().GetBackendApi().GetPlayerIdentityId(playerId);
			if (guid != "" && m_mGuids.Contains(guid))
				locked = true;
		}

		playableController.SetDefenseRotationState_S(playerId, locked, m_sFactionKey);
	}

	//------------------------------------------------------------------------------------------------
	void Load()
	{
		m_mGuids.Clear();
		m_sFactionKey = "";

		PS_DefenseRotationConfig data = new PS_DefenseRotationConfig();
		JsonLoadContext loadContext = new JsonLoadContext();
		if (!loadContext.LoadFromFile(PS_DEFENSE_ROTATION_FILE))
		{
			Print("[PS_DefenseRotation] no saved list found, starting fresh");
			return;
		}
		if (!loadContext.ReadValue("", data))
		{
			Print("[PS_DefenseRotation] saved list is unreadable, starting fresh", LogLevel.WARNING);
			return;
		}

		m_sFactionKey = data.FACTION;
		foreach (string guid : data.GUIDS)
			m_mGuids[guid] = true;

		PrintFormat("[PS_DefenseRotation] LOADED faction=%1 locked=%2", m_sFactionKey, m_mGuids.Count());
	}

	//------------------------------------------------------------------------------------------------
	void Save()
	{
		PS_DefenseRotationConfig data = new PS_DefenseRotationConfig();
		data.FACTION = m_sFactionKey;
		foreach (string guid, bool _ : m_mGuids)
			data.GUIDS.Insert(guid);

		JsonSaveContext saveContext = new JsonSaveContext();
		saveContext.WriteValue("", data);
		if (!saveContext.SaveToFile(PS_DEFENSE_ROTATION_FILE))
			Print(string.Format("[PS_DefenseRotation] failed to write %1", PS_DEFENSE_ROTATION_FILE), LogLevel.ERROR);
	}
}

class PS_DefenseRotationConfig: JsonApiStruct
{
	ref array<string> GUIDS = new array<string>;
	string FACTION;

	// BUG-112: the constructor must match the class name, otherwise RegV never runs and both fields drop out.
	void PS_DefenseRotationConfig()
	{
		RegV("GUIDS");
		RegV("FACTION");
	}
}
