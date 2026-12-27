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

	// Resolved automatic Defense Rotation sides, replicated for lobby badges and client-side checks.
	[RplProp(onRplName: "OnRpl_ResolvedSidesChanged")]
	protected string m_sResolvedDefenseSideKey = "";
	[RplProp(onRplName: "OnRpl_ResolvedSidesChanged")]
	protected string m_sResolvedAttackSideKey = "";

	protected bool m_bEnabled;
	protected int m_iCooldownMs;

	// Server-only roster of identity GUIDs slotted in the last round's defending faction.
	protected ref map<string, bool> m_mGuids = new map<string, bool>();

	// Manual defense override: empty means automatic minority-side detection is active.
	protected ref array<FactionKey> m_aManualDefenseFactions = {};
	protected ref ScriptInvoker m_OnManualDefenseFactionsChanged = new ScriptInvoker();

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
		PS_GameModeCoop gameMode = m_GameModeCoop;
		if (!gameMode && GetGame())
			gameMode = PS_GameModeCoop.Cast(GetGame().GetGameMode());
		if (gameMode)
			return gameMode.IsDefenseRotationEnabled();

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

	ScriptInvoker GetOnManualDefenseFactionsChanged()
	{
		return m_OnManualDefenseFactionsChanged;
	}

	bool HasManualDefenseFactions()
	{
		return !m_aManualDefenseFactions.IsEmpty();
	}

	bool IsManualDefenseFaction(FactionKey factionKey)
	{
		if (factionKey == "")
			return false;

		return m_aManualDefenseFactions.Contains(factionKey);
	}

	bool IsDefenseFaction(FactionKey factionKey)
	{
		if (!IsEnabled() || factionKey == "")
			return false;

		if (HasManualDefenseFactions())
			return IsManualDefenseFaction(factionKey);

		return m_sResolvedDefenseSideKey != "" && ResolveSideKey(factionKey) == m_sResolvedDefenseSideKey;
	}

	bool IsAttackFaction(FactionKey factionKey)
	{
		if (!IsEnabled() || factionKey == "")
			return false;

		if (HasManualDefenseFactions())
			return !IsManualDefenseFaction(factionKey);

		if (m_sResolvedDefenseSideKey == "")
			return false;

		return ResolveSideKey(factionKey) != m_sResolvedDefenseSideKey;
	}

	string GetResolvedDefenseSideKey()
	{
		return m_sResolvedDefenseSideKey;
	}

	string GetResolvedAttackSideKey()
	{
		return m_sResolvedAttackSideKey;
	}

	void GetManualDefenseFactions(notnull array<FactionKey> outFactions)
	{
		outFactions.Clear();
		foreach (FactionKey key : m_aManualDefenseFactions)
			outFactions.Insert(key);
	}

	protected int CollectPlayableFactions(notnull array<FactionKey> outFactions)
	{
		outFactions.Clear();
		PS_PlayableManager playableManager = PS_PlayableManager.GetInstance();
		if (!playableManager)
			return 0;

		array<PS_PlayableContainer> playables = playableManager.GetPlayablesSorted();
		foreach (PS_PlayableContainer playable : playables)
		{
			if (!playable)
				continue;

			FactionKey key = playable.GetFactionKey();
			if (key == "" || outFactions.Contains(key))
				continue;

			outFactions.Insert(key);
		}

		return outFactions.Count();
	}

	bool CanSetManualDefenseFaction(FactionKey factionKey, bool isDefense)
	{
		if (factionKey == "")
			return false;

		FactionManager fm = GetGame().GetFactionManager();
		if (!fm || !fm.GetFactionByKey(factionKey))
			return false;

		if (!isDefense)
			return IsManualDefenseFaction(factionKey);

		if (IsManualDefenseFaction(factionKey))
			return false;

		array<FactionKey> playableFactions = {};
		int totalFactions = CollectPlayableFactions(playableFactions);
		if (totalFactions < 2 || !playableFactions.Contains(factionKey))
			return false;

		int markedCount = 0;
		foreach (FactionKey playableFaction : playableFactions)
		{
			if (IsManualDefenseFaction(playableFaction))
				markedCount++;
		}

		// Allow marking multiple factions as defense, but always leave at least one non-defense faction.
		return (markedCount + 1) < totalFactions;
	}

	void SetManualDefenseFaction_S(FactionKey factionKey, bool isDefense)
	{
		if (!Replication.IsServer())
			return;

		if (!CanSetManualDefenseFaction(factionKey, isDefense))
			return;

		if (isDefense)
			m_aManualDefenseFactions.Insert(factionKey);
		else
			m_aManualDefenseFactions.RemoveItem(factionKey);

		SyncManualDefenseFactions_S();
		PrintFormat("[PS_DefenseRotation] Manual defense updated: faction=%1 defense=%2 count=%3",
			factionKey, isDefense, m_aManualDefenseFactions.Count());
	}

	void ClearManualDefenseFactions_S()
	{
		if (!Replication.IsServer() || m_aManualDefenseFactions.IsEmpty())
			return;

		m_aManualDefenseFactions.Clear();
		SyncManualDefenseFactions_S();
		Print("[PS_DefenseRotation] Manual defense cleared by admin");
	}

	protected string PackManualDefenseFactions(notnull array<FactionKey> factions)
	{
		string packed = "";
		foreach (FactionKey key : factions)
		{
			if (key == "")
				continue;

			if (packed != "")
				packed += "|";
			packed += key;
		}
		return packed;
	}

	protected void UnpackManualDefenseFactions(string packed, notnull array<FactionKey> outFactions)
	{
		outFactions.Clear();
		if (packed == "")
			return;

		array<string> tokens = {};
		packed.Split("|", tokens, true);
		foreach (string token : tokens)
		{
			FactionKey key = token.Trim();
			if (key != "" && !outFactions.Contains(key))
				outFactions.Insert(key);
		}
	}

	protected void SyncManualDefenseFactions_S()
	{
		string packed = PackManualDefenseFactions(m_aManualDefenseFactions);
		Rpc(RpcDo_SetManualDefenseFactions, packed);
		OnManualDefenseFactionsChanged_S();
		m_OnManualDefenseFactionsChanged.Invoke();
	}

	//! Server-only hook for modded extensions to recompute attack/defense access when manual defense changes.
	protected void OnManualDefenseFactionsChanged_S()
	{
		if (!m_bEnabled)
			return;

		RefreshResolvedSides_S();
		PushToPlayers();
	}

	//! Broadcast from server so admins see live defense badges and client slot checks match manual defense.
	[RplRpc(RplChannel.Reliable, RplRcver.Broadcast)]
	protected void RpcDo_SetManualDefenseFactions(string packedFactions)
	{
		UnpackManualDefenseFactions(packedFactions, m_aManualDefenseFactions);
		m_OnManualDefenseFactionsChanged.Invoke();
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
		PS_AllianceManagerComponent.GetOnAlliancesReady().Remove(OnAlliancesReady_DefenseRotation_S);

		CancelTimer();
		if (GetGame() && GetGame().GetCallqueue())
			GetGame().GetCallqueue().Remove(PushToPlayer_S);

		m_aManualDefenseFactions.Clear();
		m_OnManualDefenseFactionsChanged.Clear();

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

		PS_AllianceManagerComponent.GetOnAlliancesReady().Remove(OnAlliancesReady_DefenseRotation_S);
		PS_AllianceManagerComponent.GetOnAlliancesReady().Insert(OnAlliancesReady_DefenseRotation_S);

		if (!m_bEnabled)
		{
			RefreshResolvedSides_S();
			return;
		}

		Load();
		RefreshResolvedSides_S();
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
		RefreshResolvedSides_S();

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
	string ResolveSideKey(FactionKey factionKey)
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
	protected string ResolveExtremeSideKey_S(bool lowestWins)
	{
		PS_PlayableManager playableManager = PS_PlayableManager.GetInstance();
		if (!playableManager)
			return "";

		array<PS_PlayableContainer> playableComponents = playableManager.GetPlayablesSorted();
		map<string, int> counts = new map<string, int>();
		foreach (PS_PlayableContainer playable : playableComponents)
		{
			if (!playable)
				continue;

			string sideKey = ResolveSideKey(playable.GetFactionKey());
			if (sideKey == "")
				continue;

			if (!counts.Contains(sideKey))
				counts[sideKey] = 0;
			counts[sideKey] = counts[sideKey] + 1;
		}

		if (counts.Count() < 2)
			return "";

		int best = -1;
		string bestSideKey = "";
		bool tie = false;
		foreach (string candidateSide, int candidateCount : counts)
		{
			bool isBetter = false;
			if (best < 0)
				isBetter = true;
			else if (lowestWins)
				isBetter = candidateCount < best;
			else
				isBetter = candidateCount > best;

			if (isBetter)
			{
				best = candidateCount;
				bestSideKey = candidateSide;
				tie = false;
			}
			else if (candidateCount == best)
				tie = true;
		}

		if (tie)
			return "";

		return bestSideKey;
	}

	//------------------------------------------------------------------------------------------------
	protected string ResolveDefenseSideKey_S()
	{
		return ResolveExtremeSideKey_S(true);
	}

	//------------------------------------------------------------------------------------------------
	protected string ResolveAttackSideKey_S()
	{
		return ResolveExtremeSideKey_S(false);
	}

	//------------------------------------------------------------------------------------------------
	protected void SetResolvedSides_S(string defenseSideKey, string attackSideKey)
	{
		if (!Replication.IsServer())
			return;

		if (m_sResolvedDefenseSideKey == defenseSideKey && m_sResolvedAttackSideKey == attackSideKey)
			return;

		m_sResolvedDefenseSideKey = defenseSideKey;
		m_sResolvedAttackSideKey = attackSideKey;
		Replication.BumpMe();
		m_OnManualDefenseFactionsChanged.Invoke();
	}

	//------------------------------------------------------------------------------------------------
	protected void RefreshResolvedSides_S()
	{
		if (!Replication.IsServer())
			return;

		if (!m_bEnabled || HasManualDefenseFactions())
		{
			SetResolvedSides_S("", "");
			return;
		}

		SetResolvedSides_S(ResolveDefenseSideKey_S(), ResolveAttackSideKey_S());
	}

	//------------------------------------------------------------------------------------------------
	void OnRpl_ResolvedSidesChanged()
	{
		m_OnManualDefenseFactionsChanged.Invoke();
	}

	//------------------------------------------------------------------------------------------------
	protected void OnAlliancesReady_DefenseRotation_S()
	{
		if (!Replication.IsServer() || !m_bEnabled)
			return;

		RefreshResolvedSides_S();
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

		RefreshResolvedSides_S();

		array<PS_PlayableContainer> playableComponents = playableManager.GetPlayablesSorted();
		if (HasManualDefenseFactions())
		{
			m_mGuids.Clear();
			foreach (PS_PlayableContainer playable : playableComponents)
			{
				if (!playable || !IsManualDefenseFaction(playable.GetFactionKey()))
					continue;

				int playerId = playableManager.GetPlayerByPlayable(playable.GetRplId());
				if (playerId <= 0)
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
			PrintFormat("[PS_DefenseRotation] SNAPSHOT manualDefense=%1 locked=%2",
				PackManualDefenseFactions(m_aManualDefenseFactions), m_mGuids.Count());
			return;
		}

		map<string, int> counts = new map<string, int>();
		foreach (PS_PlayableContainer playable : playableComponents)
		{
			if (!playable)
				continue;

			string sideKey = ResolveSideKey(playable.GetFactionKey());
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

			if (ResolveSideKey(playable.GetFactionKey()) != minoritySideKey)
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

		RefreshResolvedSides_S();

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

		if (HasManualDefenseFactions() && !IsManualDefenseFaction(factionKey))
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

	override bool RplSave(ScriptBitWriter writer)
	{
		int count = m_aManualDefenseFactions.Count();
		writer.WriteInt(count);
		for (int i = 0; i < count; i++)
			writer.WriteString(m_aManualDefenseFactions[i]);

		return true;
	}

	override bool RplLoad(ScriptBitReader reader)
	{
		m_aManualDefenseFactions.Clear();

		int count;
		if (!reader.ReadInt(count) || count < 0)
			return false;

		for (int i = 0; i < count; i++)
		{
			string key;
			reader.ReadString(key);
			FactionKey fKey = key.Trim();
			if (fKey != "" && !m_aManualDefenseFactions.Contains(fKey))
				m_aManualDefenseFactions.Insert(fKey);
		}

		m_OnManualDefenseFactionsChanged.Invoke();
		return true;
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
