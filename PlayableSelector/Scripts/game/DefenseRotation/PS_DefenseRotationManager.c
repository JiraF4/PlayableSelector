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
	// Logical game day rolls over at 06:00 server local time so late-night rounds stay linked while the next day starts clean.
	static const int PS_DEFENSE_ROTATION_RESET_HOUR = 6;

	// True once the cooldown elapsed; stays false permanently when m_iCooldownMs <= 0.
	// The deadline itself is never replicated: GetGame().GetTime() is per-machine (why QTvT's cooldown died).
	[RplProp()]
	protected bool m_bUnlocked;

	protected bool m_bEnabled;
	protected int m_iCooldownMs;

	// Server-only roster of identity GUIDs slotted in the last round's defending faction.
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
		if (GetGame() && GetGame().GetCallqueue())
			GetGame().GetCallqueue().Remove(PushToPlayer_S);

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
		m_bUnlocked = false;
		if (!m_bEnabled)
			return;

		Load();
		if (gameMode.GetState() == SCR_EGameModeState.SLOTSELECTION)
			ArmCooldown_S();
	}

	//------------------------------------------------------------------------------------------------
	override void OnPlayerAuditSuccess(int playerId)
	{
		super.OnPlayerAuditSuccess(playerId);

		if (!Replication.IsServer() || !m_bEnabled)
			return;

		// Defer so PlayerController / PS_PlayableControllerComponent finish replicating to the owner client.
		GetGame().GetCallqueue().CallLater(PushToPlayer_S, 1000, false, playerId);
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
				Print("[PS_DefenseRotation] DISABLED live");
			}
			return;
		}

		if (!wasEnabled)
		{
			Load();
			m_bUnlocked = false;
			Replication.BumpMe();
			if (m_iCooldownMs > 0 && gameMode.GetState() == SCR_EGameModeState.SLOTSELECTION)
				ArmCooldown_S();
			else
				PushToPlayers();
			PrintFormat("[PS_DefenseRotation] ENABLED live locked=%1", m_mGuids.Count());
			return;
		}

		// Still enabled: cooldown <= 0 keeps the lock permanent; positive cooldown restarts on SLOTSELECTION.
		if (m_iCooldownMs <= 0)
		{
			CancelTimer();
			if (m_bUnlocked)
			{
				m_bUnlocked = false;
				Replication.BumpMe();
			}
			PushToPlayers();
			return;
		}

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

			playableController.SetDefenseRotationState_S(playerId, false);
		}
	}

	//------------------------------------------------------------------------------------------------
	// Group factions by configured alliance when ready, falling back to individual FactionKey.
	protected string PS_ResolveSideKey_S(FactionKey factionKey)
	{
		if (factionKey == "")
			return "";

		PS_AllianceManagerComponent allianceMgr = PS_AllianceManagerComponent.GetInstance();
		if (allianceMgr && allianceMgr.IsReady())
		{
			string allianceId = allianceMgr.GetAllianceId(factionKey);
			if (allianceId != "")
				return "alliance:" + allianceId;
		}

		return "faction:" + factionKey;
	}

	//------------------------------------------------------------------------------------------------
	// Round start (BRIEFING -> GAME): the side (alliance or faction) with strictly fewest mission slots becomes the locked one.
	void Snapshot_S()
	{
		if (!Replication.IsServer() || !m_bEnabled)
			return;

		PS_PlayableManager playableManager = PS_PlayableManager.GetInstance();
		if (!playableManager)
			return;

		array<PS_PlayableContainer> playableComponents = playableManager.GetPlayablesSorted();
		map<string, int> counts = new map<string, int>();
		foreach (PS_PlayableContainer playable : playableComponents)
		{
			if (!playable)
				continue;

			string sideKey = PS_ResolveSideKey_S(playable.GetFactionKey());
			if (sideKey == "")
				continue;

			if (!counts.Contains(sideKey))
				counts[sideKey] = 0;
			counts[sideKey] = counts[sideKey] + 1;
		}

		if (counts.Count() < 2)
		{
			m_mGuids.Clear();
			Save();
			CancelTimer();
			m_bUnlocked = true;
			Replication.BumpMe();
			PushUnlockToPlayers();
			PrintFormat("[PS_DefenseRotation] SNAPSHOT cleared: %1 playing side(s)", counts.Count());
			return;
		}

		int lowest = -1;
		string minoritySideKey = "";
		bool tie = false;
		foreach (string candidateSide, int count : counts)
		{
			if (lowest < 0 || count < lowest)
			{
				lowest = count;
				minoritySideKey = candidateSide;
				tie = false;
			}
			else if (count == lowest)
				tie = true;
		}

		if (tie)
		{
			m_mGuids.Clear();
			Save();
			CancelTimer();
			m_bUnlocked = true;
			Replication.BumpMe();
			PushUnlockToPlayers();
			Print("[PS_DefenseRotation] SNAPSHOT cleared: sides tied by slot count");
			return;
		}

		m_mGuids.Clear();
		foreach (PS_PlayableContainer playable : playableComponents)
		{
			int playerId = playableManager.GetPlayerByPlayable(playable.GetRplId());
			if (playerId <= 0)
				continue;

			if (PS_ResolveSideKey_S(playable.GetFactionKey()) != minoritySideKey)
				continue;

			string playerKey = GetPlayerKey_S(playerId);
			if (playerKey == "")
				playerKey = playableManager.GetPlayerIdentityGuid_S(playerId, playable.GetRplId());
			if (playerKey == "")
				continue;

			m_mGuids[playerKey] = true;
		}

		Save();
		CancelTimer();
		m_bUnlocked = true;
		Replication.BumpMe();
		PushUnlockToPlayers();
		PrintFormat("[PS_DefenseRotation] SNAPSHOT minoritySide=%1 locked=%2", minoritySideKey, m_mGuids.Count());
	}

	//------------------------------------------------------------------------------------------------
	// Slot stage opens: start the cooldown window when positive, or keep locked permanently when <= 0.
	void ArmCooldown_S()
	{
		if (!Replication.IsServer() || !m_bEnabled)
			return;

		CancelTimer();
		m_bUnlocked = false;
		if (m_iCooldownMs > 0)
			GetGame().GetCallqueue().CallLater(Unlock_S, m_iCooldownMs, false);

		Replication.BumpMe();

		if (m_GameModeCoop && m_iCooldownMs > 0)
		{
			int stageMs = m_GameModeCoop.GetStageTimerDurationMs(SCR_EGameModeState.SLOTSELECTION);
			if (m_GameModeCoop.IsStageTimerEnabled() && stageMs > 0 && m_iCooldownMs >= stageMs)
				PrintFormat("[PS_DefenseRotation] WARNING: cooldown %1ms is not shorter than the SLOTSELECTION stage (%2ms), the lock never lifts this round",
					m_iCooldownMs, stageMs);
		}

		PushToPlayers();
		PrintFormat("[PS_DefenseRotation] ARM cooldown=%1ms locked=%2", m_iCooldownMs, m_mGuids.Count());
	}

	//------------------------------------------------------------------------------------------------
	void Unlock_S()
	{
		if (!Replication.IsServer() || m_bUnlocked)
			return;

		m_bUnlocked = true;
		Replication.BumpMe();
		PushToPlayers();
		PrintFormat("[PS_DefenseRotation] UNLOCK after %1ms", m_iCooldownMs);
	}

	//------------------------------------------------------------------------------------------------
	void Clear_S()
	{
		if (!Replication.IsServer())
			return;

		CancelTimer();
		m_mGuids.Clear();
		m_bUnlocked = false;
		Replication.BumpMe();
		Save();
		PushUnlockToPlayers();
		Print("[PS_DefenseRotation] CLEARED manually by admin");
	}

	//------------------------------------------------------------------------------------------------
	// FIX (TIMER LEAK): the callqueue survives the game mode entity, so the pending unlock must be dropped.
	void CancelTimer()
	{
		if (GetGame() && GetGame().GetCallqueue())
			GetGame().GetCallqueue().Remove(Unlock_S);
	}

	//------------------------------------------------------------------------------------------------
	protected string GetPlayerKey_S(int playerId)
	{
		string guid = GetGame().GetBackendApi().GetPlayerIdentityId(playerId);
		if (guid != "")
			return guid;

		PlayerManager playerManager = GetGame().GetPlayerManager();
		if (!playerManager)
			return "";

		string name = playerManager.GetPlayerName(playerId);
		if (name == "")
			return "";

		return "name:" + name;
	}

	//------------------------------------------------------------------------------------------------
	bool AllowsJoin_S(int playerId, FactionKey factionKey)
	{
		if (!Replication.IsServer() || !m_bEnabled)
			return true;
		if (m_bUnlocked)
			return true;
		if (factionKey == "")
			return true;

		string playerKey = GetPlayerKey_S(playerId);
		if (playerKey == "" || !m_mGuids.Contains(playerKey))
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
		if (!m_bUnlocked)
		{
			string playerKey = GetPlayerKey_S(playerId);
			if (playerKey != "" && m_mGuids.Contains(playerKey))
				locked = true;
		}

		playableController.SetDefenseRotationState_S(playerId, locked);
	}

	//------------------------------------------------------------------------------------------------
	// Returns the logical game day as YYYYMMDD, treating hours before PS_DEFENSE_ROTATION_RESET_HOUR as the previous day.
	protected int GetCurrentGameDay_S()
	{
		int year, month, day, hour, minute, second;
		System.GetYearMonthDay(year, month, day);
		System.GetHourMinuteSecond(hour, minute, second);

		if (hour < PS_DEFENSE_ROTATION_RESET_HOUR)
		{
			day = day - 1;
			if (day < 1)
			{
				month = month - 1;
				if (month < 1)
				{
					month = 12;
					year = year - 1;
				}
				day = SCR_DateTimeHelper.GetMaxDayFromMonth(month, year);
			}
		}

		return year * 10000 + month * 100 + day;
	}

	//------------------------------------------------------------------------------------------------
	void Load()
	{
		m_mGuids.Clear();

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

		int currentGameDay = GetCurrentGameDay_S();
		if (data.GAME_DAY != currentGameDay)
		{
			PrintFormat("[PS_DefenseRotation] saved list expired (savedDay=%1 currentDay=%2), starting fresh",
				data.GAME_DAY, currentGameDay);
			Save();
			return;
		}

		foreach (string guid : data.GUIDS)
			m_mGuids[guid] = true;

		PrintFormat("[PS_DefenseRotation] LOADED locked=%1 gameDay=%2", m_mGuids.Count(), currentGameDay);
	}

	//------------------------------------------------------------------------------------------------
	void Save()
	{
		PS_DefenseRotationConfig data = new PS_DefenseRotationConfig();
		data.GAME_DAY = GetCurrentGameDay_S();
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
	int GAME_DAY = 0;
	ref array<string> GUIDS = new array<string>;

	// BUG-112: the constructor must match the class name, otherwise RegV never runs and the field drops out.
	void PS_DefenseRotationConfig()
	{
		RegV("GAME_DAY");
		RegV("GUIDS");
	}
}
