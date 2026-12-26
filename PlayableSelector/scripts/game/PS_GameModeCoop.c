// Coop game mode
// Open lobby on game start
// Disable respawn logic

class PS_GameModeCoopClass : SCR_BaseGameModeClass
{
}

class PS_GameModeCoop : SCR_BaseGameMode
{
	[Attribute("120000", UIWidgets.EditBox, "Time during which disconnected players reserve role for reconnection in ms, -1 for infinity time", "", category: "Reforger Lobby")]
	int m_iReconnectTime;

	[Attribute("-1", UIWidgets.EditBox, "Time during which disconnected players reserve role for reconnection in ms, -1 for infinity time", "", category: "Reforger Lobby")]
	int m_iReconnectTimeAfterBriefing;

	[Attribute("1", uiwidget: UIWidgets.CheckBox, "Game may be started only if admin on server.", category: "Reforger Lobby")]
	protected bool m_bAdminMode;

	[Attribute("0", uiwidget: UIWidgets.CheckBox, "Anyone can open lobby in game stage.", category: "Reforger Lobby")]
	protected bool m_bTeamSwitch;

	//[Attribute("0", uiwidget: UIWidgets.CheckBox, "Faction locked after selection.", category: "Reforger Lobby")]
	protected bool m_bFactionLock;

	[Attribute("0", uiwidget: UIWidgets.CheckBox, "Markers can be placed only by squad leaders and only on briefing.", category: "Reforger Lobby")]
	protected bool m_bMarkersOnlyOnBriefing;

	[Attribute("1", uiwidget: UIWidgets.CheckBox, "Squad leaders may kick a squadmate out of their lobby slot (frees the slot; the player stays connected). Admins can always free slots.", category: "Reforger Lobby")]
	protected bool m_bSquadLeaderKickSlot;

	[Attribute("1", uiwidget: UIWidgets.CheckBox, "Additionally allow squad-leader slot kick during the Briefing stage.", category: "Reforger Lobby")]
	protected bool m_bSquadLeaderKickSlotOnBriefing;

	[Attribute("0", uiwidget: UIWidgets.CheckBox, "Announce completed lobby slot swaps in global text chat.", category: "Reforger Lobby")]
	protected bool m_bAnnounceSlotSwapInChat;

	[Attribute("1", UIWidgets.CheckBox, "Save the session during GAME so a server restart with -loadSessionSave resumes from the last snapshot instead of starting over.", category: "Reforger Lobby"), RplProp()]
	protected bool m_bSessionSaves;

	bool IsSessionSavesEnabled()
	{
		return m_bSessionSaves;
	}

	void SetSessionSavesEnabled_S(bool enabled)
	{
		if (!Replication.IsServer() || m_bSessionSaves == enabled)
			return;

		m_bSessionSaves = enabled;
		Replication.BumpMe();

		SaveGameManager saveManager = GetGame().GetSaveGameManager();
		if (!enabled)
		{
			if (saveManager)
			{
				saveManager.SetSavingAllowed(false);
				saveManager.SetEnabledSaveTypes(0);
			}
			Print("[PS_Lobby] Session saves disabled by Game Master", LogLevel.NORMAL);
			return;
		}

		if (saveManager)
		{
			if (m_iInitialSaveTypes != 0)
				saveManager.SetEnabledSaveTypes(m_iInitialSaveTypes);
			else
				Print("[PS_Lobby] Session saves: save types are unticked on the mission header", LogLevel.WARNING);
		}
		AllowSavesIfReady_S();
		Print("[PS_Lobby] Session saves enabled by Game Master", LogLevel.NORMAL);
	}

	bool GetAnnounceSlotSwapInChat()
	{
		return m_bAnnounceSlotSwapInChat;
	}

	//! May a squad leader kick a squadmate's slot in the given lobby phase under current game-mode settings?
	bool CanLeaderReleaseInState(SCR_EGameModeState state)
	{
		if (!m_bSquadLeaderKickSlot)
			return false;
		if (state == SCR_EGameModeState.SLOTSELECTION)
			return true;
		if (state == SCR_EGameModeState.BRIEFING)
			return m_bSquadLeaderKickSlotOnBriefing;
		return false;
	}

	[Attribute("0", UIWidgets.CheckBox, "Instead of just the leaders, every member is moved to their factions HQ room for a common briefing.\nMoving back to group channel is still possible.", category: "Reforger Lobby")]
	bool m_bPublicCommandBriefing;

	[Attribute("0", uiwidget: UIWidgets.CheckBox, "Remove units not occupied by players.", category: "Reforger Lobby")]
	protected bool m_bRemoveRedundantUnits;

	[Attribute("0", uiwidget: UIWidgets.CheckBox, "Remove default markers on squad leaders.", category: "Reforger Lobby")]
	protected bool m_bRemoveSquadMarkers;

	[Attribute("1", UIWidgets.CheckBox, "Add a generated Squad Roster briefing page with squad composition and clickable map links.", category: "Reforger Lobby")]
	protected bool m_bBriefingSquadRosterPage;

	[Attribute("160", UIWidgets.EditBox, "Sort order of the generated Squad Roster briefing page.", category: "Reforger Lobby")]
	protected int m_iSquadRosterPageOrder;

	[Attribute("", UIWidgets.ComboBox, "Game mode states in which the generated Squad Roster briefing page is hidden.", "", ParamEnumArray.FromEnum(SCR_EGameModeState), category: "Reforger Lobby")]
	protected ref array<SCR_EGameModeState> m_aHideSquadRosterOnStates;

	[Attribute("1", UIWidgets.CheckBox, "Add a generated Uniforms Preview briefing page showing 3D character previews for allied and enemy factions.", category: "Reforger Lobby")]
	protected bool m_bBriefingUniformsPage;

	[Attribute("170", UIWidgets.EditBox, "Sort order of the generated Uniforms Preview briefing page.", category: "Reforger Lobby")]
	protected int m_iUniformsPageOrder;

	[Attribute("", UIWidgets.ComboBox, "Game mode states in which the generated Uniforms Preview briefing page is hidden.", "", ParamEnumArray.FromEnum(SCR_EGameModeState), category: "Reforger Lobby")]
	protected ref array<SCR_EGameModeState> m_aHideUniformsOnStates;

	[Attribute("60000", UIWidgets.EditBox, "Time in milliseconds before restriction zones are removed.", category: "Reforger Lobby")]
	int m_iFreezeTime;
	
	[Attribute("30000", UIWidgets.EditBox, "Startup Hard Freeze duration in milliseconds (controls locked, vehicles pinned, damage paused). 0 to disable.", category: "Reforger Lobby")]
	int m_iHardFreezeTime;

	// Deprecated / Fallback for existing missions configured with m_iDisableTime
	[Attribute("0", UIWidgets.EditBox, "", category: "")]
	int m_iDisableTime;

	[Attribute("1", UIWidgets.CheckBox, "Enable automatic stage transition timer.", category: "Reforger Lobby")]
	protected bool m_bStageTimerEnabled;

	[Attribute("1", UIWidgets.CheckBox, "Send system notification 3 seconds before automatic stage transition.", category: "Reforger Lobby")]
	protected bool m_bStageTimerNotifications;

	[Attribute("1", UIWidgets.CheckBox, "Show elapsed stage timer on active stage button when auto-advance is disabled.", category: "Reforger Lobby")]
	protected bool m_bStageElapsedTimerEnabled;

	[Attribute("8", UIWidgets.EditBox, "Minimum players required to start the PREGAME stage timer. 0 starts immediately.", category: "Reforger Lobby")]
	protected int m_iStageMinPlayers;

	[Attribute("0", UIWidgets.EditBox, "Auto-advance duration for Mission Preview (PREGAME) in ms. 0 to disable.", category: "Reforger Lobby")]
	protected int m_iStagePreviewTime;

	[Attribute("0", UIWidgets.EditBox, "Auto-advance duration for Lobby (SLOTSELECTION) in ms. 0 to disable.", category: "Reforger Lobby")]
	protected int m_iStageSlotsTime;

	[Attribute("600000", UIWidgets.EditBox, "Auto-advance duration for Briefing in ms. 0 to disable.", category: "Reforger Lobby")]
	protected int m_iStageBriefingTime;

	[Attribute("0", UIWidgets.EditBox, "Auto-advance duration for Debriefing in ms. 0 to disable.", category: "Reforger Lobby")]
	protected int m_iStageDebriefingTime;

	bool IsStageTimerManagedExternally()
	{
		return false;
	}

	bool IsStageTimerEnabled()
	{
		return m_bStageTimerEnabled && !IsStageTimerManagedExternally();
	}

	bool IsStageTimerNotificationsEnabled()
	{
		return m_bStageTimerNotifications;
	}

	bool IsStageElapsedTimerEnabled()
	{
		return m_bStageElapsedTimerEnabled;
	}

	int GetStageMinPlayers()
	{
		return m_iStageMinPlayers;
	}

	int GetStageTimerDurationMs(SCR_EGameModeState state)
	{
		switch (state)
		{
			case SCR_EGameModeState.PREGAME:
				return m_iStagePreviewTime;
			case SCR_EGameModeState.SLOTSELECTION:
				return m_iStageSlotsTime;
			case SCR_EGameModeState.BRIEFING:
				return m_iStageBriefingTime;
			case SCR_EGameModeState.DEBRIEFING:
				return m_iStageDebriefingTime;
		}
		return 0;
	}

	[Attribute("0", UIWidgets.CheckBox, "Disables text chat for alive players on game stage. Admins can always see text chat.", category: "Reforger Lobby")]
	protected bool m_bDisableChat;

	[RplProp()]
	protected float m_fGameStartTime = 0;
	[RplProp()]
	protected float m_fGameStartElapsedTime = 0;

	[RplProp()]
	protected float m_fResumedSnapshotTime = 0;
	[RplProp()]
	protected int m_iMissionEndDuration = 0;
	[RplProp()]
	protected float m_fMissionEndStartedAt = -1.0;

	float GetResumedSnapshotTime()
	{
		return m_fResumedSnapshotTime;
	}

	int GetMissionEndDuration()
	{
		return m_iMissionEndDuration;
	}

	float GetMissionEndStartedAt()
	{
		return m_fMissionEndStartedAt;
	}

	void SetMissionEndDuration_S(int duration)
	{
		if (!Replication.IsServer())
			return;
		m_iMissionEndDuration = duration;
		Replication.BumpMe();
	}

	void SetMissionEndStartedAt_S(float startedAt)
	{
		if (!Replication.IsServer())
			return;
		m_fMissionEndStartedAt = startedAt;
		Replication.BumpMe();
	}

	[Attribute("0", UIWidgets.CheckBox, "Creates a whitelist on the server for players who have taken roles and also for players specified in $profile:PS_SlotsReserver_Config.json and kicks everyone else.", category: "Reforger Lobby")]
	protected bool m_bReserveSlots;

	[Attribute("", UIWidgets.Auto, "", category: "Reforger Lobby")]
	protected ref array<ref PS_FactionRespawnCount> m_aFactionRespawnCount;
	protected ref map<FactionKey, PS_FactionRespawnCount> m_mFactionRespawnCount = new map<FactionKey, PS_FactionRespawnCount>();

	[Attribute("0", UIWidgets.CheckBox, "Disables the vanilla group menu input so the lobby's group and slot UI is used instead.", category: "Reforger Lobby")]
	protected bool m_bDisableVanillaGroupMenu;

	[Attribute("0", UIWidgets.CheckBox, "Disables forced streaming of all playable entities. This reduces replication load; distant playables may not stream until approached.", category: "Reforger Lobby")]
	protected bool m_bDisablePlayablesStreaming;

	[Attribute("0", UIWidgets.CheckBox, "Stream the world around spectator cameras via a per-connection MPObserver (deferred + throttled). Enable this when DisablePlayablesStreaming is OFF so spectators still see the action without force-streaming every playable.", category: "Reforger Lobby")]
	protected bool m_bSpectatorStreamingObserver;

	[Attribute("1", UIWidgets.CheckBox, "BRIEFING preload: pre-stream each slotted player's surroundings during the briefing via a temporary per-connection MPObserver at their slot, removed shortly after GAME starts. Spreads the briefing->game streaming over the calm briefing instead of bursting at game start. Same static/temporary pattern vanilla uses to preload a spawn point (SCR_SpawnRequestComponent) - NOT the moving whole-map spectator observer that flooded. Turn OFF if a populated test shows any replication regression.", category: "Reforger Lobby")]
	protected bool m_bBriefingPreload;
	protected bool m_bPreloadHookSubscribed; // runtime: OnSlotChangePreload subscribed to slot-change events
	protected ref array<int> m_aPreloadObservers = {}; // RplIdentity values that currently hold a preload observer (leak tracking)
	
	[Attribute("0", UIWidgets.CheckBox, "Disables the engine garbage collection system for this world.", category: "Reforger Lobby")]
	protected bool m_bDisableGarbageSystem;

	[Attribute("0", UIWidgets.CheckBox, "Restrict regular spectators to players of their remembered faction. Administrators and Game Masters can spectate any faction.", category: "Reforger Lobby")]
	protected bool m_SpectatorFactionLock;
	[Attribute("0", UIWidgets.CheckBox, "Allow first-person spectating: a spectator can watch a living player through their own camera, with their sights and weapon pose. Streams one target per spectator from that player's machine; off by default, and the spectator keeps only the camera modes it had before.", category: "Reforger Lobby")]
	protected bool m_bSpectatorFirstPerson;
	[Attribute("0", UIWidgets.CheckBox, "Lock regular spectators to first-person spectating and friendly targets. Enabling this also allows first-person spectating.", category: "Reforger Lobby")]
	protected bool m_SpectatorFirstPersonLock;


	[Attribute("0", UIWidgets.CheckBox, "Prevents players from firing weapons during the freeze period.", category: "Reforger Lobby")]
	protected bool m_bFreezeTimeShootingForbiden;
	
	[Attribute("1", UIWidgets.CheckBox, "Disables Arma Vision post-processing effects.", category: "Reforger Lobby")]
	protected bool m_bDisableArmaVision;
	
	[Attribute("0", UIWidgets.CheckBox, "Disables building mode after freeze time ends.", category: "Reforger Lobby")]
	protected bool m_bDisableBuildingModeAfterFreezeTime;
	
	[Attribute("0", UIWidgets.CheckBox, "Allow AI groups to report spotted enemies as military markers on the map (vanilla 1.8 feature). Off by default: in a lobby mission those markers reveal player squads. A faction whose own settings forbid AI reports never reports, even when this is on.", category: "Reforger Lobby")]
	protected bool m_bAllowAiSpotReports;
	
	[Attribute("-1", UIWidgets.Auto, "Maximum allowed difference between faction player counts when balancing playable selection. -1 disables this limit.", category: "Reforger Lobby (WIP)")]
	protected int m_iFactionsBalance;

	[Attribute("0", uiwidget: UIWidgets.CheckBox, "Defense Rotation: the faction that was outnumbered (defending) in the previous round stays locked for its own players this round, so nobody defends twice in a row. Keyed by identity GUID, lasts one round.", category: "Reforger Lobby"), RplProp()]
	protected bool m_bDefenseRotation;

	[Attribute("60000", uiwidget: UIWidgets.EditBox, "Defense Rotation cooldown in ms: how long after the slot stage opens that faction stays locked, then it becomes joinable again. 0 disables the unlock timer (locked permanently while Defense Rotation is enabled).", category: "Reforger Lobby"), RplProp()]
	protected int m_iDefenseRotationCooldownMs;

	[Attribute("0", UIWidgets.CheckBox, "Enables the lobby cutscene during the stage transition.", category: "Reforger Lobby (WIP)")]
	protected bool m_bShowCutscene;

	[Attribute("1", UIWidgets.CheckBox, "Holsters the player's weapon during lobby or stage transitions.", category: "Reforger Lobby (WIP)")]
	protected bool m_bHolsterWeapon;

	[Attribute("0", UIWidgets.Auto, "Sets the client maximum frame rate while the lobby menu is open. 0 leaves the current limit unchanged.", category: "Reforger Lobby (WIP)")]
	protected int m_iForceMenuFramerate;
	protected static int m_iOldMenuFramerate;

	protected ref ScriptInvokerInt m_OnGameStateChange = new ScriptInvokerInt();
	ScriptInvokerInt GetOnGameStateChange()
	{
		return m_OnGameStateChange;
	}

	protected ref ScriptInvokerString m_OnOnlyOneFactionAlive = new ScriptInvokerString();
	ScriptInvokerString GetOnOnlyOneFactionAlive()
	{
		return m_OnOnlyOneFactionAlive;
	}

	protected ref ScriptInvoker m_OnHandlePlayerKilled = new ScriptInvoker();
	ScriptInvoker GetOnHandlePlayerKilled()
	{
		return m_OnHandlePlayerKilled;
	}

	// Cache global
	protected PS_PlayableManager m_playableManager;
	protected PS_CutsceneManager m_CutsceneManager;

	// Set in OnGameEnd to suppress OnPostCompPlayerDisconnected during the end-of-session
	// disconnect burst. SCR_EditorManagerCore::OnGameEnd nulls m_aEditorEntities, so
	// pushing disconnect events after that dereferences the null map -> ~100 VMEs.
	protected bool m_bGameEnded;

	protected static PS_GameModeCoop s_Instance;
	protected bool m_bGameStarted;
	protected bool m_bResumeBegun;
	protected bool m_bResumePending;
	protected bool m_bResumeFinalising;
	protected bool m_bStartupBatchDispatched;
	protected bool m_bRosterCheckedForSaves;
	protected bool m_bResumeRefused;
	protected float m_fResumeDeadline;
	protected string m_sResumeFailure;
	protected float m_fHeldElapsed;
	protected float m_fLastSeenElapsed;
	protected ref PS_SessionRecord m_ResumeRecord;
	protected ref set<RplId> m_aPendingResumedBodies = new set<RplId>();
	protected int m_iSnapshotStartTick;
	protected int m_iInitialSaveTypes;
	protected int m_iPendingReplacements;
	protected bool m_bStopSaveRequested;
	protected bool m_bStopSaveDone;

	bool IsResumeExpected()
	{
		if (m_bGameStarted)
			return m_bResumeBegun;

		SaveGameManager saveMgr = GetGame().GetSaveGameManager();
		return m_bSessionSaves && saveMgr && saveMgr.GetActiveSave() != null;
	}

	bool IsResumeInProgress()
	{
		if (m_bResumeRefused)
			return false;
		if (m_bResumeFinalising && !m_bResumePending)
			return false;
		return IsResumeExpected();
	}

	bool IsResumePending()
	{
		return m_bResumePending;
	}

	static PS_GameModeCoop GetInstance()
	{
		if (s_Instance)
			return s_Instance;
		if (GetGame())
			return PS_GameModeCoop.Cast(GetGame().GetGameMode());
		return null;
	}

	int GetPendingReplacements()
	{
		return m_iPendingReplacements;
	}

	void AcquireReplacement_S()
	{
		if (!Replication.IsServer())
			return;
		m_iPendingReplacements++;
		DisallowSaves_S();
	}

	void ReleaseReplacement_S()
	{
		if (!Replication.IsServer())
			return;
		if (m_iPendingReplacements <= 0)
			return;
		m_iPendingReplacements--;
		if (m_iPendingReplacements == 0)
			AllowSavesIfReady_S();
		PS_SaveWaiter.ReevaluateAll();
	}

	// ------------------------------------------ Events ------------------------------------------
	
	override void EOnInit(IEntity owner)
	{
        super.EOnInit(owner);
		s_Instance = this;

		// Player faction callbacks can run before OnGameStart. Register the
		// loadout manager here so they never encounter a missing manager.
		if (GetGame().InPlayMode() && Replication.IsServer() && !GetGame().GetLoadoutManager())
			GetGame().SpawnEntity(SCR_LoadoutManager);
        
        if (!GetGame().InPlayMode() || !Replication.IsServer()){
            return;
        }
        World world = GetGame().GetWorld();
        world.FindSystem(SCR_GarbageSystem).Enable(!m_bDisableGarbageSystem);
	}

	// The lobby intentionally has no RespawnSystemComponent. The base methods
	// call m_pRespawnSystemComponent without a null check, so retain their
	// event dispatch but omit the unavailable respawn callbacks.
	override void OnPlayerAuditSuccess(int iPlayerID)
	{
		m_OnPlayerAuditSuccess.Invoke(iPlayerID);
		foreach (SCR_BaseGameModeComponent component : m_aAdditionalGamemodeComponents)
			component.OnPlayerAuditSuccess(iPlayerID);
	}

	protected override void OnPlayerRegistered(int playerId)
	{
		m_OnPlayerRegistered.Invoke(playerId);
		foreach (SCR_BaseGameModeComponent component : m_aAdditionalGamemodeComponents)
			component.OnPlayerRegistered(playerId);

		if (RplSession.Mode() == RplMode.Listen && playerId > 1)
			OnPlayerAuditSuccess(playerId);
	}
	
	override void OnGameEnd()
	{
		m_bGameEnded = true;

		PS_DefenseRotationCancelTimer();
		// FIX (TIMER LEAK): Stop all self-rescheduling timers that live on the global callqueue.
		// On server restart the GameMode entity is destroyed, but GetGame().GetCallqueue()
		// survives — keeping the old instance alive and running stale callbacks.
		GetGame().GetCallqueue().Remove(ForceFramerate);
		GetGame().GetCallqueue().Remove(ResumeCheck_S);
		PS_SaveWaiter.CancelAll();
		PS_FreezeManager freezeManager = PS_FreezeManager.Cast(FindComponent(PS_FreezeManager));
		if (freezeManager)
			freezeManager.GetOnFreezeEnded().Remove(OnFreezeTimeEnded_Internal);

		SCR_PersistenceSystem scripted = SCR_PersistenceSystem.GetScriptedInstance();
		if (scripted)
		{
			scripted.GetOnBeforeSave().Remove(OnBeforeSnapshot_S);
			scripted.GetOnAfterSave().Remove(OnAfterSnapshot_S);
			scripted.GetOnStateChanged().Remove(OnPersistenceStateChanged_S);
		}

		super.OnGameEnd();

		if (!Replication.IsServer() || !m_bSessionSaves || m_bStopSaveRequested)
			return;
		if (GetState() != SCR_EGameModeState.GAME)
			return;

		m_bStopSaveRequested = true;

		PS_SaveWaiter waiter = new PS_SaveWaiter();
		waiter.GetOnReady().Insert(OnStopSaveReady_S);
		waiter.Start();
	}

	protected void OnStopSaveReady_S(Managed context)
	{
		if (m_bStopSaveDone)
			return;

		Print("[PS_Lobby] Stop: requesting the shutdown snapshot", LogLevel.NORMAL);
		SaveGameManager saveManager = GetGame().GetSaveGameManager();
		if (saveManager)
			saveManager.RequestSavePoint(ESaveGameType.SHUTDOWN, string.Empty, ESaveGameRequestFlags.BLOCKING);
	}
	
	// ---- Anti-cheat diagnostics (server-only) ----
	// Format a single-line player identity for [PS_AntiCheat] server logs.
	// Returns: "player=ID name='Name' uuid='UUID' platform=STEAM roles=ADMIN"
	static string PS_AntiCheatPlayerIdentity(int playerId)
	{
		PlayerManager pm = GetGame().GetPlayerManager();
		if (!pm)
			return string.Format("player=%1", playerId);
		string name = pm.GetPlayerName(playerId);
		string uuid = GetGame().GetBackendApi().GetPlayerIdentityId(playerId);
		string platformStr = SCR_Global.GetPlatformName(pm.GetPlatformKind(playerId));
		EPlayerRole roles = pm.GetPlayerRoles(playerId);
		string roleStr = "NONE";
		if (roles & EPlayerRole.ADMINISTRATOR)
			roleStr = "ADMIN";
		return string.Format("player=%1 name='%2' uuid='%3' platform=%4 roles=%5",
			playerId, name, uuid, platformStr, roleStr);
	}

	override void OnGameStart()
	{
		super.OnGameStart();
		s_Instance = this;

		if (Replication.IsServer())
			InitSessionSaves_S();


		PS_DefenseRotationInit_S();
		PS_InputLock.ResetStatic();

		// Server startup: log build info once so it appears in every session's server log.
		if (Replication.IsServer())
		{
			ServerInfo serverInfo = GetGame().GetServerInfo();
			string srvName = "unknown";
			string srvScenario = "unknown";
			int srvPlayerLimit = -1;
			bool srvIsModded = false;
			if (serverInfo)
			{
				srvName = serverInfo.GetName();
				srvScenario = serverInfo.GetScenarioName();
				srvPlayerLimit = serverInfo.GetPlayerLimit();
				srvIsModded = serverInfo.IsModded();
			}
			PrintFormat("[PS_AntiCheat] SERVER START: experimentalBuild=%1 crossPlay=%2 serverName='%3' scenario='%4' playerLimit=%5 isModded=%6",
				GetGame().IsExperimentalBuild(),
				GetGame().IsCrossPlayEnabled(),
				srvName,
				srvScenario,
				srvPlayerLimit,
				srvIsModded);

			PS_StageTimerManager stageTimer = PS_StageTimerManager.Cast(FindComponent(PS_StageTimerManager));
			if (stageTimer)
				stageTimer.Initialize_S(this);
		}

		// Disable vanilla team-kill auto-kick: the lobby mod handles its own kill tracking
		// (PS_KillListManager / broadcast kill feed) and admins manage punishments manually.
		SCR_AdditionalGameModeSettingsComponent additionalSettings = SCR_AdditionalGameModeSettingsComponent.GetInstance();
		if (additionalSettings && additionalSettings.IsTeamKillingPunished())
			additionalSettings.SetEnableTeamKillPunishment_S(false);

		// Vanilla SCR_PlayerLoadoutComponent logs "Loadout manager is missing in the world!"
		// on every player spawn when no SCR_LoadoutManager entity exists. Spawn one if the
		// world/prefab did not include a BaseLoadoutManagerComponent.
		if (!GetGame().GetLoadoutManager())
			GetGame().SpawnEntity(SCR_LoadoutManager);

		InputManager inputManager = GetGame().GetInputManager();
		if (inputManager && m_bDisableVanillaGroupMenu)
		{
			inputManager.RemoveActionListener("ShowScoreboard", EActionTrigger.DOWN, ArmaReforgerScripted.OnShowPlayerList);
			inputManager.RemoveActionListener("ShowGroupMenu", EActionTrigger.DOWN, ArmaReforgerScripted.OnShowGroupMenu);
		}

		Widget FreezeTimeCounterOverlay = GetGame().GetWorkspace().FindAnyWidget("FreezeTimeCounterOverlay");
		if (FreezeTimeCounterOverlay)
			FreezeTimeCounterOverlay.RemoveFromHierarchy();

		m_playableManager = PS_PlayableManager.GetInstance();
		m_CutsceneManager = PS_CutsceneManager.GetInstance();

		foreach (PS_FactionRespawnCount factionRespawnCount : m_aFactionRespawnCount)
		{
			m_mFactionRespawnCount.Insert(
				factionRespawnCount.m_sFactionKey,
				factionRespawnCount
			);
		}
		/*
		string loadSave = GameSessionStorage.s_Data.Get("SCR_SaveFileManager_FileNameToLoad");
		if (loadSave != "")
		{
			SCR_SaveManagerCore saveManager = GetGame().GetSaveManager();
			saveManager.Load(loadSave);
		}
		*/
		if (RplSession.Mode() != RplMode.Dedicated) {
			GetGame().GetMenuManager().OpenMenu(ChimeraMenuPreset.WaitScreen);
			GetGame().GetInputManager().AddActionListener("OpenLobby", EActionTrigger.DOWN, Action_OpenLobby);
		}

		GetGame().GetCallqueue().CallLater(AddAdvanceAction, 0, false);

		GetGame().GetCallqueue().CallLater(RegisterEditorClosed, 100, false);

		if (!Replication.IsServer() && m_iForceMenuFramerate != 0)
		{
			BaseContainer video = GetGame().GetEngineUserSettings().GetModule("VideoUserSettings");
			video.Get("MaxFps", m_iOldMenuFramerate);
			video.Set("MaxFps", m_iForceMenuFramerate);
			GetGame().GetCallqueue().CallLater(ForceFramerate, 1000, true);
		}
	}
	void ForceFramerate()
	{
		BaseContainer video = GetGame().GetEngineUserSettings().GetModule("VideoUserSettings");
		if (PS_GameModeCoop.Cast(GetGame().GetGameMode()).GetState() == SCR_EGameModeState.GAME)
		{
			video.Set("MaxFps", m_iOldMenuFramerate);
			GetGame().UserSettingsChanged();

			GetGame().GetCallqueue().Remove(ForceFramerate);
		}
		else
		{
			int currentFramerate;
			video.Get("MaxFps", currentFramerate);
			if (currentFramerate != m_iForceMenuFramerate)
			{
				video.Set("MaxFps", m_iForceMenuFramerate);
				GetGame().UserSettingsChanged();
			}
		}
	}

	void RegisterEditorClosed()
	{
		SCR_EditorModeEntity editorModeEntity = SCR_EditorModeEntity.GetInstance();
		if (editorModeEntity)
		{
			editorModeEntity.GetOnClosed().Insert(EditorClosed);
		}
		else
			GetGame().GetCallqueue().CallLater(RegisterEditorClosed, 100, false);
	}
	
	void FreezeTimerAdvance(int time)
	{
		PS_FreezeManager freezeManager = PS_FreezeManager.GetInstance();
		if (freezeManager)
			freezeManager.FreezeTimerAdvance_S(time);
	}
	
	void FreezeTimerEnd()
	{
		PS_FreezeManager freezeManager = PS_FreezeManager.GetInstance();
		if (freezeManager)
			freezeManager.FreezeTimerEnd_S();
	}

	void EditorClosed()
	{
		PlayerController playerController = GetGame().GetPlayerController();
		if (!playerController)
			return;
		PS_PlayableControllerComponent playableController = PS_PlayableControllerComponent.Cast(playerController.FindComponent(PS_PlayableControllerComponent));
		if (!playableController)
			return;

		playableController.SaveCameraTransform();
		playableController.SwitchFromObserver();
		
		IEntity entity = playerController.GetControlledEntity();
		if (!entity)
		{
			playableController.SwitchToMenu(SCR_EGameModeState.GAME);
			return;
		}

		// FIX BUG-44 (ref: PodvalLobbyCrashFix/Scripts/Game/Modded/CrashFix_PS_GameModeCoop.c): мертвый игрок,
		// закрывший GM-редактор, зависал в трупе — SwitchFromObserver выше уже снёс камеру/меню спектатора,
		// а ванильный fallthrough возвращал управление в уничтоженное тело. Пересоздаём спектатор сразу,
		// с позицией от трупа. Проверка по базовому SCR_DamageManagerComponent (покрывает и Character-наследника).
		SCR_DamageManagerComponent deadDmg = SCR_DamageManagerComponent.Cast(entity.FindComponent(SCR_DamageManagerComponent));
		if (deadDmg && deadDmg.GetState() == EDamageState.DESTROYED)
		{
			playableController.SwitchToObserver(entity);
		}
	}
	
	void AddAdvanceAction()
	{
		SCR_ChatPanelManager chatPanelManager = SCR_ChatPanelManager.GetInstance();
		ChatCommandInvoker invoker = chatPanelManager.GetCommandInvoker("adv");
		invoker.Insert(AdvanceStage_Callback);
		invoker = chatPanelManager.GetCommandInvoker("lom");
		invoker.Insert(LoadMap_Callback);
		invoker = chatPanelManager.GetCommandInvoker("sav");
		invoker.Insert(ExportMissionData_Callback);
		invoker = chatPanelManager.GetCommandInvoker("tst");
		invoker.Insert(Test_Callback);
		invoker = chatPanelManager.GetCommandInvoker("pgc");
		invoker.Insert(PlayGameConfig_Callback);
		invoker = chatPanelManager.GetCommandInvoker("res");
		invoker.Insert(Respawn_Callback);
		invoker = chatPanelManager.GetCommandInvoker("rei");
		invoker.Insert(RespawnInit_Callback);
		invoker = chatPanelManager.GetCommandInvoker("unc");
		invoker.Insert(ForceUnconsious_Callback);
		invoker = chatPanelManager.GetCommandInvoker("spw");
		invoker.Insert(SpawnInit_Callback);
		invoker = chatPanelManager.GetCommandInvoker("spp");
		invoker.Insert(SpawnPosition_Callback);
		invoker = chatPanelManager.GetCommandInvoker("fta");
		invoker.Insert(FreezeTimerAdvance_Callback);
		invoker = chatPanelManager.GetCommandInvoker("fte");
		invoker.Insert(FreezeTimerEnd_Callback);
		invoker = chatPanelManager.GetCommandInvoker("hf");
		invoker.Insert(HardFreeze_Callback);
		invoker = chatPanelManager.GetCommandInvoker("hardfreeze");
		invoker.Insert(HardFreeze_Callback);
		invoker = chatPanelManager.GetCommandInvoker("hft");
		invoker.Insert(HardFreeze_Callback);
		invoker = chatPanelManager.GetCommandInvoker("hfe");
		invoker.Insert(HardFreezeEnd_Callback);
		invoker = chatPanelManager.GetCommandInvoker("hfte");
		invoker.Insert(HardFreezeEnd_Callback);
		invoker = chatPanelManager.GetCommandInvoker("cmc");
		invoker.Insert(CopyAllMarkersToClipboard_Callback);
		invoker = chatPanelManager.GetCommandInvoker("lmc");
		invoker.Insert(LoadAllMarkersToClipboard_Callback);
		invoker = chatPanelManager.GetCommandInvoker("start");
		invoker.Insert(StageTimerStart_Callback);
		invoker = chatPanelManager.GetCommandInvoker("pause");
		invoker.Insert(StageTimerPause_Callback);
		invoker = chatPanelManager.GetCommandInvoker("timer");
		invoker.Insert(StageTimerSet_Callback);
		invoker = chatPanelManager.GetCommandInvoker("drclear");
		invoker.Insert(DefenseRotationClear_Callback);
		invoker = chatPanelManager.GetCommandInvoker("snapshot");
		invoker.Insert(Snapshot_Callback);
	}

	void Snapshot_Callback(SCR_ChatPanel panel, string data)
	{
		PlayerController playerController = GetGame().GetPlayerController();
		if (!playerController)
			return;

		PS_PlayableControllerComponent playableController = PS_PlayableControllerComponent.Cast(playerController.FindComponent(PS_PlayableControllerComponent));
		if (!playableController)
			return;

		if (!PS_PlayersHelper.IsAdminOrServer())
			return;

		if (GetState() != SCR_EGameModeState.GAME)
			return;

		playableController.Snapshot();
	}
	
	
	void CopyAllMarkersToClipboard_Callback(SCR_ChatPanel panel, string data)
	{
		PS_PlayableManager playableManager = PS_PlayableManager.GetInstance();
		PlayerController playerController = GetGame().GetPlayerController();
		if (!playableManager.IsPlayerGroupLeader(playerController.GetPlayerId())) return;
		
		SCR_MapMarkerManagerComponent markerMgr = SCR_MapMarkerManagerComponent.GetInstance();
		array<SCR_MapMarkerBase> markers = markerMgr.GetStaticMarkers();
		
		PS_MapMarkersBaseJson mapMarkers = new PS_MapMarkersBaseJson();
		foreach (SCR_MapMarkerBase marker : markers)
		{
			PS_MapMarkerBaseJson markerJson = marker.PS_GetMapMarkerBaseJson();
			mapMarkers.m_aMapMarkers.Insert(markerJson);
		}
		JsonSaveContext saveContext = new JsonSaveContext();
		saveContext.WriteValue("", mapMarkers);
		System.ExportToClipboard(saveContext.SaveToString());
	}
	
	
	void LoadAllMarkersToClipboard_Callback(SCR_ChatPanel panel, string data)
	{
		PS_PlayableManager playableManager = PS_PlayableManager.GetInstance();
		PlayerController playerController = GetGame().GetPlayerController();
		if (!playableManager.IsPlayerGroupLeader(playerController.GetPlayerId())) return;
		
		if (GetState() != SCR_EGameModeState.BRIEFING)
			return;
		
		string json = System.ImportFromClipboard();
		
		JsonLoadContext loadContext = new JsonLoadContext();
		loadContext.LoadFromString(json);
		
		PS_MapMarkersBaseJson mapMarkers = new PS_MapMarkersBaseJson();
		loadContext.ReadValue("", mapMarkers);
		
		SCR_MapMarkerManagerComponent markerMgr = SCR_MapMarkerManagerComponent.GetInstance();
		foreach (PS_MapMarkerBaseJson markerJson : mapMarkers.m_aMapMarkers)
		{
			SCR_MapMarkerBase marker = markerJson.GetMapMarkerBase();
			marker.SetMarkerFactionFlags(0);
			FactionManager factionManager = GetGame().GetFactionManager();
			if (factionManager)
			{
				Faction markerOwnerFaction = SCR_FactionManager.SGetPlayerFaction(GetGame().GetPlayerController().GetPlayerId());
				if (markerOwnerFaction)
					marker.AddMarkerFactionFlags(factionManager.GetFactionIndex(markerOwnerFaction));
			}
			
			markerMgr.InsertStaticMarker(marker, false, false);
		}
	}
	
	void FreezeTimerAdvance_Callback(SCR_ChatPanel panel, string data)
	{
		if (!PS_PlayersHelper.IsAdminOrServer())
			return;
		
		PlayerController playerController = GetGame().GetPlayerController();
		PS_PlayableControllerComponent playableController = PS_PlayableControllerComponent.Cast(playerController.FindComponent(PS_PlayableControllerComponent));
		if (!playableController)
			return;
		
		if (GetState() != SCR_EGameModeState.GAME || IsFreezeTimeEnd())
			return;
		
		playableController.FreezeTimerAdvance(data.ToInt());
	}
	
	void FreezeTimerEnd_Callback(SCR_ChatPanel panel, string data)
	{
		if (!PS_PlayersHelper.IsAdminOrServer())
			return;
		
		PlayerController playerController = GetGame().GetPlayerController();
		if (!playerController)
			return;

		PS_PlayableControllerComponent playableController = PS_PlayableControllerComponent.Cast(playerController.FindComponent(PS_PlayableControllerComponent));
		if (!playableController)
			return;
		
		if (GetState() != SCR_EGameModeState.GAME || IsFreezeTimeEnd())
			return;
		
		playableController.FreezeTimerEnd();
	}

	void HardFreeze_Callback(SCR_ChatPanel panel, string data)
	{
		PlayerController playerController = GetGame().GetPlayerController();
		if (!playerController)
			return;

		PS_PlayableControllerComponent playableController = PS_PlayableControllerComponent.Cast(playerController.FindComponent(PS_PlayableControllerComponent));
		if (!playableController)
			return;
		
		if (!PS_PlayersHelper.IsAdminOrServer())
			return;
		
		if (GetState() != SCR_EGameModeState.GAME)
			return;

		data = data.Trim();
		if (data == "")
		{
			SCR_ChatPanelManager chatPanelManager = SCR_ChatPanelManager.GetInstance();
			ChatCommandInvoker invoker = chatPanelManager.GetCommandInvoker("smsg");
			invoker.Invoke(null, "#PS-HardFreeze_Help");
			return;
		}

		int seconds = data.ToInt();
		if (seconds == 0 && data != "0")
		{
			SCR_ChatPanelManager chatPanelManager = SCR_ChatPanelManager.GetInstance();
			ChatCommandInvoker invoker = chatPanelManager.GetCommandInvoker("smsg");
			invoker.Invoke(null, "#PS-HardFreeze_InvalidArg");
			return;
		}

		PS_FreezeManager freezeManager = PS_FreezeManager.GetInstance();
		if (seconds < 0 && freezeManager && !freezeManager.IsHardFreezeActive())
		{
			SCR_ChatPanelManager chatPanelManager = SCR_ChatPanelManager.GetInstance();
			ChatCommandInvoker invoker = chatPanelManager.GetCommandInvoker("smsg");
			invoker.Invoke(null, "#PS-HardFreeze_NotActive");
			return;
		}

		playableController.HardFreeze(seconds);
	}

	/**
	 * @brief Обработка /hfe: досрочное снятие административной паузы с 5-секундным буфером
	 */
	void HardFreezeEnd_Callback(SCR_ChatPanel panel, string data)
	{
		PlayerController playerController = GetGame().GetPlayerController();
		if (!playerController)
			return;

		PS_PlayableControllerComponent playableController = PS_PlayableControllerComponent.Cast(playerController.FindComponent(PS_PlayableControllerComponent));
		if (!playableController)
			return;

		if (!PS_PlayersHelper.IsAdminOrServer())
			return;

		if (GetState() != SCR_EGameModeState.GAME)
			return;

		PS_FreezeManager freezeManager = PS_FreezeManager.GetInstance();
		if (freezeManager && !freezeManager.IsHardFreezeActive())
		{
			SCR_ChatPanelManager chatPanelManager = SCR_ChatPanelManager.GetInstance();
			if (!chatPanelManager)
				return;

			ChatCommandInvoker invoker = chatPanelManager.GetCommandInvoker("smsg");
			if (invoker)
				invoker.Invoke(null, "#PS-HardFreeze_NotActive");
			return;
		}

		playableController.HardFreeze(0);
	}

	void StageTimerStart_Callback(SCR_ChatPanel panel, string data)
	{
		PS_StageTimerManager stageTimer = PS_StageTimerManager.GetInstance();
		if (!stageTimer || !stageTimer.IsTimerEnabled())
			return;

		if (!PS_PlayersHelper.IsAdminOrServer())
			return;

		PlayerController playerController = GetGame().GetPlayerController();
		if (!playerController)
			return;

		PS_PlayableControllerComponent playableController = PS_PlayableControllerComponent.Cast(playerController.FindComponent(PS_PlayableControllerComponent));
		if (playableController)
			playableController.StageTimerStart();
	}

	void DefenseRotationClear_Callback(SCR_ChatPanel panel, string data)
	{
		if (!PS_PlayersHelper.IsAdminOrServer())
			return;

		PlayerController playerController = GetGame().GetPlayerController();
		if (!playerController)
			return;

		PS_PlayableControllerComponent playableController = PS_PlayableControllerComponent.Cast(playerController.FindComponent(PS_PlayableControllerComponent));
		if (playableController)
			playableController.ClearDefenseRotation();
	}

	void StageTimerPause_Callback(SCR_ChatPanel panel, string data)
	{
		PS_StageTimerManager stageTimer = PS_StageTimerManager.GetInstance();
		if (!stageTimer || !stageTimer.IsTimerEnabled())
			return;

		if (!PS_PlayersHelper.IsAdminOrServer())
			return;

		PlayerController playerController = GetGame().GetPlayerController();
		if (!playerController)
			return;

		PS_PlayableControllerComponent playableController = PS_PlayableControllerComponent.Cast(playerController.FindComponent(PS_PlayableControllerComponent));
		if (playableController)
			playableController.StageTimerPause();
	}

	void StageTimerSet_Callback(SCR_ChatPanel panel, string data)
	{
		PS_StageTimerManager stageTimer = PS_StageTimerManager.GetInstance();
		if (!stageTimer || !stageTimer.IsTimerEnabled())
			return;

		if (!PS_PlayersHelper.IsAdminOrServer())
			return;

		PlayerController playerController = GetGame().GetPlayerController();
		if (!playerController)
			return;

		PS_PlayableControllerComponent playableController = PS_PlayableControllerComponent.Cast(playerController.FindComponent(PS_PlayableControllerComponent));
		if (!playableController)
			return;

		data = data.Trim();
		if (data.IsEmpty())
			return;

		if (data.StartsWith("+") || data.StartsWith("-"))
		{
			string numStr = data.Substring(1, data.Length() - 1).Trim();
			int delta = numStr.ToInt();
			if (delta <= 0)
				return;

			if (data.StartsWith("-"))
				delta = -delta;

			playableController.StageTimerSet(delta, true);
			return;
		}

		int seconds = data.ToInt();
		if (seconds <= 0)
			return;

		playableController.StageTimerSet(seconds, false);
	}

	void SpawnPosition_Callback(SCR_ChatPanel panel, string data)
	{
		PlayerController playerController = GetGame().GetPlayerController();
		PS_PlayableControllerComponent playableController = PS_PlayableControllerComponent.Cast(playerController.FindComponent(PS_PlayableControllerComponent));
		if (!playableController)
			return;
		
		array<string> outTokens = {};
		data.Split(" ", outTokens, true);
		string positionStr = outTokens[0];
		positionStr.Replace("|", " ");
		positionStr.Replace("<", " ");
		positionStr.Replace(">", " ");
		positionStr.Replace(",", " ");
		vector position = positionStr.ToVector();
		
		playableController.SpawnPrefab(data, position);
	}
	
	void SpawnInit_Callback(SCR_ChatPanel panel, string data)
	{
		PlayerController playerController = GetGame().GetPlayerController();
		PS_PlayableControllerComponent playableController = PS_PlayableControllerComponent.Cast(playerController.FindComponent(PS_PlayableControllerComponent));
		if (!playableController)
			return;

		playableController.SpawnPrefab(data, "0 0 0");
	}

	void ForceUnconsious_Callback(SCR_ChatPanel panel, string data)
	{
		SCR_ChimeraCharacter character = SCR_ChimeraCharacter.Cast(SCR_PlayerController.GetLocalControlledEntity());
		if (!character)
			return;
		CharacterControllerComponent characterControllerComponent = character.GetCharacterController();
		if (characterControllerComponent.IsUnconscious())
			return;
		characterControllerComponent.SetUnconscious(true);
		GetGame().GetCallqueue().CallLater(ResetUnconsious, 400, false, characterControllerComponent);
	}
	void ResetUnconsious(CharacterControllerComponent characterControllerComponent)
	{
		characterControllerComponent.SetUnconscious(false);
	}

	void Respawn_Callback(SCR_ChatPanel panel, string data)
	{
		PlayerController playerController = GetGame().GetPlayerController();
		PS_PlayableControllerComponent playableController = PS_PlayableControllerComponent.Cast(playerController.FindComponent(PS_PlayableControllerComponent));
		if (!playableController)
			return;

		playableController.ForceRespawnPlayer();
	}

	void RespawnInit_Callback(SCR_ChatPanel panel, string data)
	{
		PlayerController playerController = GetGame().GetPlayerController();
		PS_PlayableControllerComponent playableController = PS_PlayableControllerComponent.Cast(playerController.FindComponent(PS_PlayableControllerComponent));
		if (!playableController)
			return;

		playableController.ForceRespawnPlayer(true);
	}

	void Test_Callback(SCR_ChatPanel panel, string data)
	{
		MemoryStatsSnapshot snapshot = new MemoryStatsSnapshot();
		int statsCount = MemoryStatsSnapshot.GetStatsCount();
		for (int i = 0; i < statsCount; i++)
		{
			Print(MemoryStatsSnapshot.GetStatName(i));
			Print(snapshot.GetStatValue(i));
		}
	}

	void ExportMissionData_Callback(SCR_ChatPanel panel, string data)
	{
		PS_MissionDataManager.GetInstance().WriteToFile();
	}

	void LoadMap_Callback(SCR_ChatPanel panel, string data)
	{
		PlayerController playerController = GetGame().GetPlayerController();
		PS_PlayableControllerComponent playableController = PS_PlayableControllerComponent.Cast(playerController.FindComponent(PS_PlayableControllerComponent));

		PlayerManager playerManager = GetGame().GetPlayerManager();
		EPlayerRole playerRole = playerManager.GetPlayerRoles(playerController.GetPlayerId());
		if (!PS_PlayersHelper.IsAdminOrServer()) return;

		playableController.LoadMission(data);
	}

	void AdvanceStage_Callback(SCR_ChatPanel panel, string data)
	{
		if (!PS_PlayersHelper.IsAdminOrServer())
			return;

		PlayerController playerController = GetGame().GetPlayerController();
		if (!playerController)
			return;

		PS_PlayableControllerComponent playableController = PS_PlayableControllerComponent.Cast(playerController.FindComponent(PS_PlayableControllerComponent));
		if (playableController)
			playableController.AdvanceGameState(GetState());
	}

	void PlayGameConfig_Callback(SCR_ChatPanel panel, string data)
	{
		if (data == "")
			return;
		Resource resource = BaseContainerTools.LoadContainer(data);
		if (!resource)
			return;
		GameStateTransitions.RequestScenarioChangeTransition(data, "", "");
	}

	void removeRestrictedZones()
	{
		PS_FreezeManager freezeManager = PS_FreezeManager.GetInstance();
		if (freezeManager)
			freezeManager.RemoveRestrictedZones_S();
	}

	protected PS_FactionRespawnCount GetFactionRespawnCount(FactionKey factionKey)
	{
		if (m_mFactionRespawnCount.Contains(factionKey))
		{
			return m_mFactionRespawnCount[factionKey];
		}
		return null;
	}

	//------------------------------------------------------------------------------------------------
	//! @workaround Enfusion Steam persona duplication when testing multiple local peers
	//! Disambiguates duplicate player names on connect by appending index or '(Peer N)' tag.
	protected string ResolveUniquePlayerName_S(int playerId, string baseName)
	{
		if (baseName.IsEmpty())
			return baseName;

		PlayerManager pm = GetGame().GetPlayerManager();
		if (!pm)
			return baseName;

		PS_PlayableManager playableManager = PS_PlayableManager.GetInstance();
		if (!playableManager)
			return baseName;

		// Detect if this is local/peer testing (no backend GUID)
		string guid = GetGame().GetBackendApi().GetPlayerIdentityId(playerId);
		bool isPeer = guid.IsEmpty();
		string tag = "Peer ";
		if (!isPeer)
			tag = "";

		array<int> playerIds = new array<int>();
		pm.GetPlayers(playerIds);

		array<int> usedIndices = new array<int>();
		bool firstNeedsRename = false;
		int firstId = -1;
		string prefix = baseName + " (" + tag;

		foreach (int existingId : playerIds)
		{
			if (existingId == playerId)
				continue;

			string existingName = playableManager.GetPlayerName(existingId);
			if (existingName.IsEmpty())
				existingName = pm.GetPlayerName(existingId);

			if (existingName == baseName)
			{
				usedIndices.Insert(1);
				firstNeedsRename = true;
				firstId = existingId;
			}
			else if (existingName.IndexOf(prefix) == 0)
			{
				int prefixLen = prefix.Length();
				int closeParen = existingName.IndexOf(")");
				if (closeParen > prefixLen)
				{
					int idx = existingName.Substring(prefixLen, closeParen - prefixLen).ToInt();
					if (idx > 0)
						usedIndices.Insert(idx);
				}
			}
		}

		if (usedIndices.IsEmpty())
			return baseName;

		if (firstNeedsRename && firstId > 0)
		{
			string newFirstName = string.Format("%1 (%21)", baseName, tag);
			playableManager.SetPlayerName(firstId, newFirstName);
		}

		int assignedIdx = 1;
		while (usedIndices.Contains(assignedIdx))
		{
			assignedIdx++;
		}

		string resolvedName = string.Format("%1 (%2%3)", baseName, tag, assignedIdx);
		Print(string.Format("[PS_Lobby] Disambiguated duplicate player name: player %1 ('%2') -> '%3'", playerId, baseName, resolvedName), LogLevel.NORMAL);
		return resolvedName;
	}

	//------------------------------------------------------------------------------------------------
	protected void RegisterPlayerName_S(int playerId)
	{
		if (!Replication.IsServer())
			return;

		PlayerManager pm = GetGame().GetPlayerManager();
		if (!pm)
			return;

		string name = pm.GetPlayerName(playerId);
		if (name.IsEmpty())
		{
			GetGame().GetCallqueue().CallLater(RegisterPlayerName_S, 200, false, playerId);
			return;
		}

		PS_PlayableManager playableManager = PS_PlayableManager.GetInstance();
		if (!playableManager)
			return;

		name = ResolveUniquePlayerName_S(playerId, name);
		playableManager.SetPlayerName(playerId, name);
	}

	protected override void OnPlayerConnected(int playerId)
	{
		// Anti-cheat: log every connection with full identity (server-only).
		if (Replication.IsServer())
			PrintFormat("[PS_AntiCheat] CONNECT: %1", PS_AntiCheatPlayerIdentity(playerId));

		PS_PlayableManager playableManager = PS_PlayableManager.GetInstance();

		if (Replication.IsServer())
			RegisterPlayerName_S(playerId);

		// TODO: remove CallLater
		#ifdef WORKBENCH
		GetGame().GetCallqueue().CallLater(SpawnInitialEntity, 500, false, playerId);
		#else
		GetGame().GetCallqueue().CallLater(SpawnInitialEntity, 100, false, playerId);
		#endif

		// Restore reconnecting players' faction/slot AFTER vanilla SCR_ReconnectComponent has run
		// (it applies on audit success, shortly after connect, and would otherwise leave the player
		// factionless -> wrong-side markers). No-op for genuinely fresh joins (no cached GUID data).
		if (!m_bResumePending)
			GetGame().GetCallqueue().CallLater(playableManager.RestorePlayerReconnectData, 2500, false, playerId);

		// Briefing preload: a reconnecting / late-joining player arrives on a fresh connection, so (re)place
		// their preload observer at their slot AFTER the reconnect-restore above has re-applied it. Idempotent
		// + self-guarded (no-op outside briefing / when off / when un-slotted).
		if (Replication.IsServer() && m_bBriefingPreload)
			GetGame().GetCallqueue().CallLater(PreloadObserverForPlayer_S, 3000, false, playerId);

		if (Replication.IsServer())
		{
			PS_VoNRoomsManager vonRoomsManager = PS_VoNRoomsManager.GetInstance();
			if (vonRoomsManager)
			{
				vonRoomsManager.SetPlayerParked_S(playerId, false);
				vonRoomsManager.SetPlayerChannel_S(playerId, PS_VoNRoomsManager.GetLobbyChannelKey());
			}
		}


		m_OnPlayerConnected.Invoke(playerId);
	}

	protected override bool HandlePlayerKilled(int playerId, IEntity playerEntity, IEntity killerEntity, notnull Instigator killer)
	{
		if (!m_OnHandlePlayerKilled)
			m_OnHandlePlayerKilled = new ScriptInvoker();
		m_OnHandlePlayerKilled.Invoke(playerId, playerEntity, killerEntity, killer);

		// Defer the broadcast by 0ms so it runs at the start of the next frame rather than
		// from the engine's AfterSimulate/strict-Rpl-cycle context (Rpc() / local broadcast
		// invoke are silently dropped when invoked from inside AfterSimulate during a kill).
		GetGame().GetCallqueue().CallLater(BroadcastKillEventData, 0, false, playerId, playerEntity, killerEntity, killer);

		// The lobby deliberately has no RespawnSystemComponent. Returning true would
		// enter SCR_BaseGameMode.OnPlayerKilled(), which blindly dereferences its
		// missing m_pRespawnSystemComponent. The event above already feeds the lobby's
		// kill export and broadcast; mark the vanilla path as handled.
		return false;
	}

	void BroadcastKillEventData(int playerId, IEntity playerEntity, IEntity killerEntity, notnull Instigator killer)
	{
		if (!Replication.IsServer())
			return;

		PS_VoNRoomsManager vonRoomsManager = PS_VoNRoomsManager.GetInstance();
		if (vonRoomsManager && playerId > 0 && GetGame().GetPlayerManager().GetPlayerController(playerId))
			vonRoomsManager.SetPlayerParked_S(playerId, false);

		PS_PlayableManager pm = PS_PlayableManager.GetInstance();
		int killerPlayerId = killer.GetInstigatorPlayerID();

		PS_KillInfo killInfo = new PS_KillInfo();
		killInfo.m_iVictimPlayerId = playerId;
		killInfo.m_iKillerPlayerId = killerPlayerId;

		RplId victimPlayable = RplId.Invalid();
		RplId killerPlayable = RplId.Invalid();

		if (playerId > 0 && pm)
		{
			killInfo.m_sVictimName = pm.GetPlayerName(playerId);

			// Victim's squad/group name - resolved now, while the slot is still assigned (the slot is
			// released ~200ms later by TryRespawn -> SwitchToInitialEntity, after this 0ms-deferred broadcast).
			victimPlayable = pm.GetPlayableByPlayer(playerId);
			if (victimPlayable != RplId.Invalid())
			{
				int callsign = pm.GetGroupCallsignByPlayable(victimPlayable);
				// Remembered faction - the live one is already cleared to "" by the death->spectator switch.
				SCR_Faction vFaction = SCR_Faction.Cast(GetGame().GetFactionManager().GetFactionByKey(pm.GetPlayerFactionKeyRemembered(playerId)));
				if (vFaction && callsign >= 0)
					killInfo.m_sVictimSquad = PS_GroupHelper.GroupCallsignToGroupName(vFaction, callsign);
			}
		}
		if (killerPlayerId > 0 && pm)
		{
			killInfo.m_sKillerName = pm.GetPlayerName(killerPlayerId);
			killerPlayable = pm.GetPlayableByPlayer(killerPlayerId);
		}

		PS_KillListManager killListManager = PS_KillListManager.GetInstance();
		if (killListManager)
			killListManager.FillKillInfoWeaponAndDistance(playerEntity, killerEntity, killerPlayerId, killInfo);

		killInfo.m_iMatchTimeSeconds = Math.Round(GetElapsedTime());

		// Resolve victim and killer factions: in-world entity first, then slot prefab, then player faction
		FactionKey victimFaction = ResolveKillParticipantFaction(playerId, playerEntity, pm);
		killInfo.m_sVictimFactionKey = victimFaction;

		FactionKey killerFaction = ResolveKillParticipantFaction(killerPlayerId, killerEntity, pm);
		killInfo.m_sKillerFactionKey = killerFaction;

		killInfo.m_bIsTeamKill = IsAlliedKill(playerId, killerPlayerId, victimFaction, killerFaction);

		PS_KillLocationData_S serverLoc = new PS_KillLocationData_S();
		if (playerEntity)
		{
			vector vMat[4];
			playerEntity.GetWorldTransform(vMat);
			serverLoc.m_vVictimPos = vMat[3];
			serverLoc.m_vVictimForward = vMat[2];
			serverLoc.m_bHasVictimPos = true;
		}
		serverLoc.m_VictimPlayableId = victimPlayable;

		IEntity resolvedKillerEntity = killerEntity;
		if (!resolvedKillerEntity && killerPlayerId > 0)
			resolvedKillerEntity = GetGame().GetPlayerManager().GetPlayerControlledEntity(killerPlayerId);
		if (resolvedKillerEntity)
		{
			vector kMat[4];
			resolvedKillerEntity.GetWorldTransform(kMat);
			serverLoc.m_vKillerPos = kMat[3];
			serverLoc.m_vKillerForward = kMat[2];
			serverLoc.m_bHasKillerPos = true;
		}
		serverLoc.m_KillerPlayableId = killerPlayable;

		string killData = BuildKillData(killInfo);
		PrintFormat("[PS_GameModeCoop] BroadcastKillEventData victimId=%1 killerId=%2 dataLen=%3", killInfo.m_iVictimPlayerId, killInfo.m_iKillerPlayerId, killData.Length());
		Rpc(RPC_BroadcastKillEvent, killData);
		RPC_BroadcastKillEvent(killData);

		if (killListManager)
		{
			int killIndex = killListManager.GetKillHistory().Count() - 1;
			if (killIndex >= 0)
				killListManager.SetServerKillLocation_S(killIndex, serverLoc);
		}
	}

	static FactionKey ResolveKillParticipantFaction(int playerId, IEntity entity, PS_PlayableManager pm)
	{
		FactionKey factionKey = "";
		if (entity)
		{
			SCR_ChimeraCharacter character = SCR_ChimeraCharacter.Cast(entity);
			if (character && character.GetFaction())
				factionKey = character.GetFaction().GetFactionKey();
			else
			{
				FactionAffiliationComponent fAffil = FactionAffiliationComponent.Cast(entity.FindComponent(FactionAffiliationComponent));
				if (fAffil && fAffil.GetAffiliatedFaction())
					factionKey = fAffil.GetAffiliatedFaction().GetFactionKey();
			}
		}
		if (factionKey == "" && playerId > 0 && pm)
		{
			factionKey = pm.GetSlotFactionForPlayer(playerId);
			if (factionKey == "")
				factionKey = pm.GetPlayerFactionKey(playerId);
			if (factionKey == "")
				factionKey = pm.GetPlayerFactionKeyRemembered(playerId);
		}
		return factionKey;
	}

	static bool IsAlliedKill(int victimPlayerId, int killerPlayerId, FactionKey victimFaction, FactionKey killerFaction)
	{
		if (victimPlayerId <= 0 || killerPlayerId <= 0 || victimPlayerId == killerPlayerId)
			return false;

		return PS_AllianceManagerComponent.AreFactionsAllied(victimFaction, killerFaction);
	}

	protected string BuildKillData(PS_KillInfo killInfo)
	{
		// 16 fields: stable framing across all spectator kill list fields
		string killData;
		killData = killInfo.m_iVictimPlayerId.ToString();
		killData = killData + "|" + killInfo.m_iKillerPlayerId.ToString();
		killData = killData + "|" + KillDataField(killInfo.m_sVictimName);
		killData = killData + "|" + KillDataField(killInfo.m_sKillerName);
		killData = killData + "|" + KillDataField(killInfo.m_sVictimSquad);
		killData = killData + "|" + KillDataField(killInfo.m_sAmmoType);
		killData = killData + "|" + killInfo.m_fDistance.ToString();
		killData = killData + "|" + killInfo.m_eLastHitZoneGroup.ToString();
		string tk;
		if (killInfo.m_bIsTeamKill)
			tk = "1";
		else
			tk = "0";
		killData = killData + "|" + tk;
		killData = killData + "|" + KillDataField(killInfo.m_sWeaponName);
		killData = killData + "|" + killInfo.m_iMatchTimeSeconds.ToString();
		killData = killData + "|" + KillDataField(killInfo.m_sVictimFactionKey);
		killData = killData + "|" + KillDataField(killInfo.m_sKillerFactionKey);
		killData = killData + "|" + KillDataField(killInfo.m_sWeaponIconPath);
		killData = killData + "|" + killInfo.m_iMagazineCapacity.ToString();
		killData = killData + "|" + KillDataField(killInfo.m_sAmmoCaliber);
		return killData;
	}

	// Replace an empty string with a "-" placeholder and strip any "|" so it cannot break the field framing.
	protected string KillDataField(string value)
	{
		if (value == "")
			return "-";
		value.Replace("|", " ");
		return value;
	}

	[RplRpc(RplChannel.Reliable, RplRcver.Broadcast)]
	void RPC_BroadcastKillEvent(string killData)
	{
		PS_KillListManager killListManager = PS_KillListManager.GetInstance();
		if (!killListManager)
		{
			Print("[PS_GameModeCoop] RPC_BroadcastKillEvent: PS_KillListManager instance is null");
			return;
		}
		killListManager.RPC_KillEvent(killData);
	}

	// Update state for disconnected and start timer if need (DO NOT DELETE CONTROLED ENTITY)
	protected override void OnPlayerDisconnected(int playerId, KickCauseCode cause, int timeout)
	{
		// Anti-cheat: log every disconnect with identity + reason (server-only).
		if (Replication.IsServer())
			PrintFormat("[PS_AntiCheat] DISCONNECT: %1 cause=%2 timeout=%3",
				PS_AntiCheatPlayerIdentity(playerId), cause, timeout);

		PlayerManager playerManager = GetGame().GetPlayerManager();
		SCR_PlayerController playerController;
		if (playerManager)
			playerController = SCR_PlayerController.Cast(playerManager.GetPlayerController(playerId));

		// Reconnect state and VoN cleanup must survive an already-destroyed controller.
		PS_PlayableManager playableManager = PS_PlayableManager.GetInstance();
		if (playableManager)
		{
			// Cancel any pending zombie RestorePlayerReconnectData for this playerId. If the player
			// disconnects BEFORE the 2500ms reconnect-restore delay fires, the uncancelled CallLater
			// would execute on the dead playerId — consuming the GUID cache and permanently assigning
			// the slot to a ghost ID, locking the real player out on their next reconnect.
			// Note: Callqueue.Remove() in Enfusion only accepts a function ref (no extra args), so
			// we flag the playerId as cancelled and RestorePlayerReconnectData checks it on entry.
			playableManager.CancelPendingReconnectRestore(playerId);
			// Cache faction/slot by GUID now, while the playerId-keyed state still exists, so the player
			// keeps their side (and map markers) when they reconnect under a new playerId.
			playableManager.StorePlayerReconnectData(playerId);
			playableManager.SetPlayerState(playerId, PS_EPlayableControllerState.Disconected);
			if (m_iReconnectTime > 0) GetGame().GetCallqueue().CallLater(RemoveDisconnectedPlayer, m_iReconnectTime, false, playerId);
		}

		// Body-less: delete this player's VoN proxy (a reconnecting player gets a fresh one).
		PS_VoNRoomsManager vonRoomsManager = PS_VoNRoomsManager.GetInstance();
		if (vonRoomsManager)
			vonRoomsManager.RemoveProxy_S(playerId);

		IEntity controlledEntity;
		if (playerController)
		{
			controlledEntity = playerController.GetControlledEntity();
			if (controlledEntity)
			{
				RplComponent rpl = RplComponent.Cast(controlledEntity.FindComponent(RplComponent));
				if (rpl)
					rpl.GiveExt(RplIdentity.Local(), false);
			}
		}

		if (m_OnPlayerDisconnected)
			m_OnPlayerDisconnected.Invoke(playerId, cause, timeout);

		// NOTE: vanilla would call m_pRespawnSystemComponent.OnPlayerDisconnected_S here, but this
		// lobby disables the respawn system (it is a no-op stub). The stub's modded no-op override is
		// also bypassed at runtime by another addon re-modding SCR_RespawnSystemComponent, so the
		// vanilla body runs and dereferences a null m_SpawnLogic - ~124 server VMEs per session.
		// The respawn system does nothing here, so we simply do not call it.

		// Guard: SCR_EditorManagerCore::OnGameEnd nulls m_aEditorEntities, so pushing disconnect
		// events after that dereferences the null map → 32+ VMEs per session-end disconnect burst.
		// Both the additional-gamemode-component iteration AND the post-component invoker are gated
		// behind m_bGameEnded: the editor core is an additional gamemode component and its own
		// OnPlayerDisconnected dereferences the same null m_aEditorEntities. At end-of-session the
		// vanilla cleanup is unnecessary anyway (the world is tearing down).
		if (!m_bGameEnded)
		{
			foreach (SCR_BaseGameModeComponent comp : m_aAdditionalGamemodeComponents)
			{
				comp.OnPlayerDisconnected(playerId, cause, timeout);
			}

			SCR_EditorManagerCore editorCore = SCR_EditorManagerCore.Cast(
				SCR_EditorManagerCore.GetInstance(SCR_EditorManagerCore));
			if (editorCore)
				m_OnPostCompPlayerDisconnected.Invoke(playerId, cause, timeout);
		}

		if (IsMaster())
		{
			if (controlledEntity)
			{
				if (SCR_ReconnectComponent.GetInstance())
				{
					if (SCR_ReconnectComponent.GetInstance().HandlePlayerDisconnect(playerId, cause))	// if conditions to allow reconnect pass, skip the entity delete
					{
						CharacterControllerComponent charController = CharacterControllerComponent.Cast(controlledEntity.FindComponent(CharacterControllerComponent));
						if (charController)
						{
							charController.SetMovement(0, vector.Forward);
						}

						CompartmentAccessComponent compAccess = CompartmentAccessComponent.Cast(controlledEntity.FindComponent(CompartmentAccessComponent)); // TODO nullcheck
						if (compAccess)
						{
							BaseCompartmentSlot compartment = compAccess.GetCompartment();
							if (compartment)
							{
								CarControllerComponent carController = CarControllerComponent.Cast(compartment.GetVehicle().FindComponent(CarControllerComponent));
								if (carController)
								{
									carController.Shutdown();
									carController.StopEngine(false);
								}
							}
						}

						return;
					}
				}
			}
		}
	}

	/**
	 * @issue BUG-120
	 * @cause Dividing by playables[factionKey] == 0 caused Division by zero, and decrementing an absent currentFaction inserted stale entries.
	 * @solution Allow empty factionKeyPlayer immediately, decrement currentFaction only when present, and skip factions with playables <= 0.
	 */
	bool CanJoinFaction(FactionKey factionKeyPlayer, FactionKey currentFaction)
	{
		if (m_iFactionsBalance == -1)
			return true;
		if (factionKeyPlayer == currentFaction || factionKeyPlayer == "")
			return true;

		map<FactionKey, int> players = new map<FactionKey, int>();
		map<FactionKey, int> playables = new map<FactionKey, int>();
		array<PS_PlayableContainer> playableComponents = m_playableManager.GetPlayablesSorted();
		foreach (PS_PlayableContainer playable : playableComponents)
		{
			FactionKey factionKey = playable.GetFactionKey();

			if (!players.Contains(factionKey))
				players[factionKey] = 0;
			if (!playables.Contains(factionKey))
				playables[factionKey] = 0;

			playables[factionKey] = playables[factionKey] + 1;
			int playerId = m_playableManager.GetPlayerByPlayable(playable.GetRplId());
			if (playerId > 0)
				players[factionKey] = players[factionKey] + 1;
		}
		if (currentFaction != "" && players.Contains(currentFaction))
			players[currentFaction] = players[currentFaction] - 1;

		float maxFaction = 0;
		foreach (FactionKey factionKey, int count : playables)
			if (maxFaction < count)
				maxFaction = count;

		// Scale
		int minFaction = 999;
		foreach (FactionKey factionKey, int count : players)
		{
			int factionPlayables;
			if (!playables.Find(factionKey, factionPlayables) || factionPlayables <= 0)
				continue;
			int scaledCount = players[factionKey] * (maxFaction / factionPlayables);
			if (minFaction > scaledCount)
				minFaction = scaledCount;
		}

		int currentCount = 0;
		players.Find(factionKeyPlayer, currentCount);
		int diff = currentCount - minFaction;

		return diff <= m_iFactionsBalance;
	}


	// ------------------------------------------ Defense Rotation ------------------------------------------
	// The rule lives in PS_DefenseRotationManager. These wrappers keep the hooks, the UI and the slot RPCs
	// working when the game mode entity has no such component attached.

	bool IsDefenseRotationEnabled()
	{
		return m_bDefenseRotation;
	}

	int GetDefenseRotationCooldownMs()
	{
		return m_iDefenseRotationCooldownMs;
	}

	void SetDefenseRotation(bool defenseRotation)
	{
		if (!Replication.IsServer())
			return;
		if (m_bDefenseRotation == defenseRotation)
			return;

		m_bDefenseRotation = defenseRotation;
		Replication.BumpMe();
		PS_DefenseRotationApplyToggles_S();
	}

	void SetDefenseRotationCooldownMs(int cooldownMs)
	{
		if (!Replication.IsServer())
			return;
		if (cooldownMs < 0)
			cooldownMs = 0;
		if (m_iDefenseRotationCooldownMs == cooldownMs)
			return;

		m_iDefenseRotationCooldownMs = cooldownMs;
		Replication.BumpMe();
		PS_DefenseRotationApplyToggles_S();
	}

	// No component means nothing was ever armed, so nothing can be locked.
	bool IsDefenseRotationUnlocked()
	{
		if (!m_bDefenseRotation)
			return true;

		PS_DefenseRotationManager manager = PS_DefenseRotationManager.GetInstance();
		if (!manager)
			return true;

		return manager.IsUnlocked();
	}

	void PS_DefenseRotationInit_S()
	{
		PS_DefenseRotationManager manager = PS_DefenseRotationManager.GetInstance();
		if (manager)
			manager.Initialize_S(this);
	}

	void PS_DefenseRotationSnapshot_S()
	{
		PS_DefenseRotationManager manager = PS_DefenseRotationManager.GetInstance();
		if (manager)
			manager.Snapshot_S();
	}

	void PS_DefenseRotationArmCooldown_S()
	{
		PS_DefenseRotationManager manager = PS_DefenseRotationManager.GetInstance();
		if (manager)
			manager.ArmCooldown_S();
	}

	void PS_DefenseRotationApplyToggles_S()
	{
		PS_DefenseRotationManager manager = PS_DefenseRotationManager.GetInstance();
		if (manager)
			manager.ApplyToggles_S(this);
	}

	void PS_DefenseRotationCancelTimer()
	{
		PS_DefenseRotationManager manager = PS_DefenseRotationManager.GetInstance();
		if (manager)
			manager.CancelTimer();
	}

	void PushDefenseRotationToPlayer_S(int playerId)
	{
		PS_DefenseRotationManager manager = PS_DefenseRotationManager.GetInstance();
		if (manager)
			manager.PushToPlayer_S(playerId);
	}

	// Server authority check for the slot RPCs; admins bypass it at the call site.
	bool PS_DefenseRotationAllowsJoin_S(int playerId, FactionKey factionKey)
	{
		PS_DefenseRotationManager manager = PS_DefenseRotationManager.GetInstance();
		if (!manager)
			return true;

		return manager.AllowsJoin_S(playerId, factionKey);
	}

	// ------------------------------------------ Actions ------------------------------------------
	// Open lobby in game
	void Action_OpenLobby()
	{
		PlayerController playerController = GetGame().GetPlayerController();
		PlayerManager playerManager = GetGame().GetPlayerManager();
		PS_PlayableControllerComponent playableController = PS_PlayableControllerComponent.Cast(playerController.FindComponent(PS_PlayableControllerComponent));
		EPlayerRole playerRole = playerManager.GetPlayerRoles(playerController.GetPlayerId());
		
		if (!m_bTeamSwitch && !PS_PlayersHelper.IsAdminOrServer()) return;

		MenuBase lobbyMenu = GetGame().GetMenuManager().FindMenuByPreset(ChimeraMenuPreset.CoopLobby);
		if (!lobbyMenu)
			GetGame().GetMenuManager().OpenMenu(ChimeraMenuPreset.CoopLobby);
	}


	// Force open current game state menu
	void OpenCurrentMenuOnClients()
	{
		if (RplSession.Mode() != RplMode.Dedicated) RPC_OpenCurrentMenu(GetState());
		Rpc(RPC_OpenCurrentMenu, GetState());
	}
	[RplRpc(RplChannel.Reliable, RplRcver.Broadcast)]
	void RPC_OpenCurrentMenu(SCR_EGameModeState state)
	{
		PlayerController playerController = GetGame().GetPlayerController();
		if (!playerController) return;
		if (playerController.GetPlayerId() == 0) return;
		PS_PlayableControllerComponent playableController = PS_PlayableControllerComponent.Cast(playerController.FindComponent(PS_PlayableControllerComponent));
		playableController.SwitchToMenu(state);
	}

	void SpawnInitialEntity(int playerId)
	{
		#ifdef WORKBENCH
		IEntity WBCharacter = GetGame().GetPlayerManager().GetPlayerControlledEntity(playerId);
		if (WBCharacter)
			return;
		#endif

		// The player may have disconnected during the spawn delay (rampant on a busy server with
		// reconnect churn). Bail before spawning so we neither deref a null controller nor leak a body.
		PlayerManager playerManager = GetGame().GetPlayerManager();
		SCR_PlayerController playerController = SCR_PlayerController.Cast(playerManager.GetPlayerController(playerId));
		if (!playerController)
			return;
		PS_PlayableControllerComponent playableController = PS_PlayableControllerComponent.Cast(playerController.FindComponent(PS_PlayableControllerComponent));
		if (!playableController)
			return;

		// Body-less: spawn the player's VoN proxy (menu/spectator voice host) instead of a
		// controlled InitialPlayer character. The player controls NOTHING in the lobby - the
		// proxy is an uncontrolled, replicated-to-all entity, not a streaming body.
		PS_VoNRoomsManager VoNRoomsManager = PS_VoNRoomsManager.GetInstance();
		if (VoNRoomsManager)
		{
			VoNRoomsManager.SpawnProxy_S(playerId);
			if (Replication.IsServer())
			{
				VoNRoomsManager.QueueSlotChannelUpdate_S(playerId);
				// Diagnostic: if this connection is a reconnect, log the immediate (pre-slot-restore) channel and
				// start the timer; RestorePlayerReconnectData logs the matching "slot restored after Xms" line.
				PS_PlayableManager pm = PS_PlayableManager.GetInstance();
				if (pm)
					pm.TraceReconnectConnect(playerId);
			}
		}
	}

	void TryRespawn(RplId playableId, int playerId)
	{
		PS_PlayableManager playableManager = PS_PlayableManager.GetInstance();
		if (playableManager && playableId != RplId.Invalid() && playableManager.GetPlayableById(playableId))
		{
			PS_PlayableComponent playableComponent = playableManager.GetPlayableById(playableId).GetPlayableComponent();
			if (!playableComponent)
				return;

			FactionAffiliationComponent factionAffiliationComponent = playableComponent.GetFactionAffiliationComponent();
			Faction faction = factionAffiliationComponent.GetDefaultAffiliatedFaction();
			FactionKey factionKey = faction.GetFactionKey();
			PS_FactionRespawnCount factionRespawns = GetFactionRespawnCount(factionKey);
			if (!factionRespawns || factionRespawns.m_iCount == 0)
			{
				SwitchToInitialEntity(playerId);
				return;
			}
			ResourceName prefabToSpawn = playableComponent.GetNextRespawn(factionRespawns.m_iCount == -1);
			if (factionRespawns.m_iCount > 0)
				factionRespawns.m_iCount--;
			if (prefabToSpawn != "")
			{
				int time = factionRespawns.m_iTime;
				if (factionRespawns.m_bWaveMode)
					time = factionRespawns.m_iTime - Math.Mod(GetGame().GetWorld().GetWorldTime(), time);
				if (playerId > 0)
					playableComponent.OpenRespawnMenu(time);

				PS_RespawnData respawnData = new PS_RespawnData(playableComponent, prefabToSpawn);
				GetGame().GetCallqueue().CallLater(Respawn, time, false, playerId, respawnData);
				return;
			}
		}

		SwitchToInitialEntity(playerId);
	}

	void Respawn(int playerId, PS_RespawnData respawnData)
	{
		if (m_bSessionSaves && GetGame().GetSaveGameManager() && GetGame().GetSaveGameManager().IsBusy())
		{
			PS_SaveWaiter waiter = new PS_SaveWaiter(new PS_RespawnWaitContext(playerId, respawnData));
			waiter.GetOnReady().Insert(OnRespawnSaveIdle_S);
			waiter.Start();
			return;
		}

		ExecuteRespawn_S(playerId, respawnData);
	}

	protected void OnRespawnSaveIdle_S(Managed context)
	{
		PS_RespawnWaitContext waitCtx = PS_RespawnWaitContext.Cast(context);
		if (!waitCtx || m_bGameEnded)
			return;

		ExecuteRespawn_S(waitCtx.m_iPlayerId, waitCtx.m_RespawnData);
	}

	protected void ExecuteRespawn_S(int playerId, PS_RespawnData respawnData)
	{
		if (!respawnData || !m_playableManager)
			return;

		SCR_AIGroup aiGroup = m_playableManager.GetPlayerGroupByPlayable(respawnData.m_Id);
		if (!aiGroup)
			return;
		SCR_AIGroup playabelGroup = aiGroup.GetSlave();
		if (!playabelGroup)
			return;

		AcquireReplacement_S();

		Resource resource = Resource.Load(respawnData.m_sPrefabName);
		EntitySpawnParams params = new EntitySpawnParams();
		Math3D.MatrixCopy(respawnData.m_aSpawnTransform, params.Transform);
		IEntity entity = GetGame().SpawnEntityPrefab(resource, GetGame().GetWorld(), params);
		if (!entity)
		{
			ReleaseReplacement_S();
			return;
		}

		playabelGroup.AddAIEntityToGroup(entity);

		PS_PlayableComponent playableComponentNew = PS_PlayableComponent.Cast(entity.FindComponent(PS_PlayableComponent));
		if (!playableComponentNew)
		{
			ReleaseReplacement_S();
			return;
		}
		playableComponentNew.SetPlayable(true);

		GetGame().GetCallqueue().Call(SwitchToSpawnedEntity, playerId, respawnData, entity, 4);
	}

	void SwitchToSpawnedEntity(int playerId, PS_RespawnData respawnData, IEntity entity, int frameCounter)
	{
		if (frameCounter > 0) // Await four frames
		{
			GetGame().GetCallqueue().Call(SwitchToSpawnedEntity, playerId, respawnData, entity, frameCounter - 1);
			return;
		}

		PS_PlayableManager playableManager = PS_PlayableManager.GetInstance();
		if (entity && playableManager)
		{
			PS_PlayableComponent playableComponent = PS_PlayableComponent.Cast(entity.FindComponent(PS_PlayableComponent));
			if (playableComponent)
			{
				RplId playableId = playableComponent.GetRplId();
				playableComponent.CopyState(respawnData);
				if (playerId > 0)
				{
					playableManager.SetPlayerPlayable(playerId, playableId);
					playableManager.ForceSwitch(playerId);
				}
			}
		}

		ReleaseReplacement_S();
	}

	void SwitchToInitialEntity(int playerId)
	{
		if (playerId <= 0)
			return;
		PlayerManager playerManager = GetGame().GetPlayerManager();
		PS_PlayableManager playableManager = PS_PlayableManager.GetInstance();
		playableManager.SetPlayerPlayable(playerId, RplId.Invalid());
		playableManager.ApplyPlayable(playerId);

		// Body-less spectator: the player keeps their corpse as the controlled entity; tell the owning
		// client to open the spectator camera + menu (client-local) and move its VoN to the global
		// channel. See PS_PlayableControllerComponent.RPC_EnterSpectator.
		SendPlayerToSpectator_S(playerId);
	}

	// Server: move the player to the global VoN channel and trigger their client-side spectator camera.
	void SendPlayerToSpectator_S(int playerId)
	{
		if (!Replication.IsServer())
			return;

		PS_VoNRoomsManager vonMgr = PS_VoNRoomsManager.GetInstance();
		if (vonMgr)
		{
			vonMgr.SetPlayerParked_S(playerId, false);
			vonMgr.SetPlayerChannel_S(playerId, PS_VoNRoomsManager.GetLobbyChannelKey());
		}

		SCR_PlayerController pc = SCR_PlayerController.Cast(GetGame().GetPlayerManager().GetPlayerController(playerId));
		if (!pc)
			return;
		PS_PlayableControllerComponent ctrl = pc.PS_GetPLayableComponent();
		if (ctrl)
		{
			ctrl.EnterSpectatorOwner();
		}
	}

	// If after m_iReconnectTime player still disconnected release playable
	void RemoveDisconnectedPlayer(int playerId)
	{
		PS_PlayableManager playableManager = PS_PlayableManager.GetInstance();
		PS_EPlayableControllerState state = playableManager.GetPlayerState(playerId);
		if (state != PS_EPlayableControllerState.Disconected)
			return;
		// Don't release a slot a reconnecting player has already re-claimed: their GUID reservation
		// re-links the slot to a NEW playerId, while this stale id stays "Disconnected". Only release if
		// this id still actually holds the slot.
		RplId playable = playableManager.GetPlayableByPlayer(playerId);
		if (playable != RplId.Invalid() && playableManager.GetPlayerByPlayable(playable) != playerId)
			return;
		playableManager.SetPlayerPlayable(playerId, RplId.Invalid());
		// Disconnected IDs stay absent from channel state; reconnect receives a new player ID.
	}

	// Resolve the final slot state on authority after coalescing assignment events.
	void AssignPhaseVoiceChannel(int playerId)
	{
		if (!Replication.IsServer() || !GetGame().GetPlayerManager().GetPlayerController(playerId))
			return;
		PS_PlayableManager playableManager = PS_PlayableManager.GetInstance();
		PS_VoNRoomsManager vonRoomsManager = PS_VoNRoomsManager.GetInstance();
		if (!playableManager || !vonRoomsManager)
			return;
		RplId playableId = playableManager.GetPlayableByPlayer(playerId);
		FactionKey slotFactionKey = playableManager.GetSlotFactionForPlayer(playerId);
		if (playableId == RplId.Invalid() || slotFactionKey == "")
		{
			playableManager.SetPlayerFactionKey(playerId, "");
			vonRoomsManager.SetPlayerChannel_S(playerId, PS_VoNRoomsManager.GetLobbyChannelKey());
			return;
		}
		if (slotFactionKey != playableManager.GetPlayerFactionKey(playerId))
			playableManager.SetPlayerFactionKey(playerId, slotFactionKey);
		PS_PlayableContainer playableContainer = playableManager.GetPlayableById(playableId);
		if (GetState() == SCR_EGameModeState.GAME && playableContainer && playableContainer.GetDamageState() == EDamageState.DESTROYED)
		{
			vonRoomsManager.SetPlayerChannel_S(playerId, PS_VoNRoomsManager.GetLobbyChannelKey());
			return;
		}
		if (GetState() == SCR_EGameModeState.BRIEFING && playableManager.IsPlayerGroupLeader(playerId))
			vonRoomsManager.SetPlayerChannel_S(playerId, PS_VoNRoomsManager.GetCommandChannelKey(slotFactionKey));
		else
		{
			string groupChannel = playableManager.GetGroupVonRoomName(playableId);
			if (groupChannel == "")
				groupChannel = PS_VoNRoomsManager.GetFactionChannelKey(slotFactionKey);
			vonRoomsManager.SetPlayerChannel_S(playerId, groupChannel);
		}
	}

	override void OnGameStateChanged()
	{
		super.OnGameStateChanged();

		PS_PlayableManager playableManager = PS_PlayableManager.GetInstance();
		array<int> playerIds = new array<int>();
		GetGame().GetPlayerManager().GetPlayers(playerIds);

		SCR_EGameModeState state = GetState();
		if (Replication.IsServer() && playableManager)
		{
			SCR_EGameModeState expectedTimerState = playableManager.GetStartTimerExpectedState();
			if (expectedTimerState != SCR_EGameModeState.NULL && state != expectedTimerState)
				playableManager.CancelStartTimer_S();
			playableManager.CancelSlotSwapsForState_S(state);
		}
		m_OnGameStateChange.Invoke(state);
		if (Replication.IsServer())
		{
			PS_StageTimerManager stageTimer = PS_StageTimerManager.GetInstance();
			if (stageTimer)
				stageTimer.OnGameStateChanged_S(state);
		}

		PS_VoNRoomsManager vonMgr = PS_VoNRoomsManager.GetInstance();
		if (Replication.IsServer() && vonMgr)
		{
			vonMgr.UpdateAllParked_S();
			// Possession can settle after the state-change invokers complete.
			GetGame().GetCallqueue().CallLater(vonMgr.UpdateAllParked_S, 0, false);
		}

		if (Replication.IsServer() && vonMgr && state != SCR_EGameModeState.BRIEFING)
			vonMgr.EvictInvalidAllianceMembers_S();

		switch (state)
		{
			case SCR_EGameModeState.SLOTSELECTION:
				PS_DefenseRotationArmCooldown_S();
				break;

			case SCR_EGameModeState.BRIEFING: // Force move to voice rooms
				// Reserve slots from briefing onward: hold a disconnected player's slot indefinitely so a
				// reconnect in any phase from briefing returns them to their playable. Previously this hold
				// only switched on at game start (StartGame), so a disconnect during a long briefing could
				// release the slot before the player got back.
				if (Replication.IsServer())
					m_iReconnectTime = m_iReconnectTimeAfterBriefing;
				// Per-player channel assignment is shared with reconnect (AssignPhaseVoiceChannel) so a
				// reconnecting player lands in their group/command channel instead of the "" default.
				foreach (int playerId : playerIds)
					AssignPhaseVoiceChannel(playerId);
				if (m_bHolsterWeapon)
					playableManager.HolsterWeapons();

				// Briefing preload (opt-in, server): stream each slotted player's surroundings now,
				// staggered, so the briefing->game control switch finds them already streamed instead of
				// bursting all at once at game start. The OnPlayerPlayableChange hook keeps each observer on
				// the player's CURRENT slot as they re-pick / reconnect during briefing.
				if (Replication.IsServer() && m_bBriefingPreload)
				{
					if (!m_bPreloadHookSubscribed)
					{
						playableManager.GetOnPlayerPlayableChange().Insert(OnSlotChangePreload);
						m_bPreloadHookSubscribed = true;
					}
					int preloadDelay = 0;
					foreach (int preloadPlayerId : playerIds)
					{
						if (playableManager.GetPlayableByPlayer(preloadPlayerId) == RplId.Invalid())
							continue;
						GetGame().GetCallqueue().CallLater(PreloadObserverForPlayer_S, preloadDelay, false, preloadPlayerId);
						preloadDelay += 250; // stagger so clusters don't all start streaming together
					}
				}
				// Client reference: snapshot local observer count once the staggered server inserts finish.
				if (!Replication.IsServer() && m_bBriefingPreload)
					GetGame().GetCallqueue().CallLater(LogClientObserverCountLater, 12000, false, "briefing+12s");
				break;
			case SCR_EGameModeState.GAME:
				// Control of the slot character now provides relevance, so drop the temporary preload
				// observers a few seconds after the switch settles.
				if (Replication.IsServer() && m_bBriefingPreload)
					GetGame().GetCallqueue().CallLater(RemoveBriefingPreloadObservers, 5000, false);
				// Client reference: snapshot after the server's teardown should have run (should be back to baseline).
				if (!Replication.IsServer() && m_bBriefingPreload)
					GetGame().GetCallqueue().CallLater(LogClientObserverCountLater, 6500, false, "game+6.5s post-removal");
				break;
			case SCR_EGameModeState.DEBRIEFING:
				if (Replication.IsServer())
				{
					CloseSavePhase_S();
					DiscardSnapshots_S();
				}
				break;
		}
	}

	// Briefing preload (server): put a temporary per-connection MPObserver at the player's slot so the
	// engine streams that area in during the calm briefing. Removed by RemoveBriefingPreloadObservers once
	// the player controls the slot character at GAME. Same static/temporary shape vanilla uses to preload a
	// spawn (SCR_SpawnRequestComponent) - NOT the moving whole-map spectator observer that flooded.
	void PreloadObserverForPlayer_S(int playerId)
	{
		if (!m_bBriefingPreload || GetState() != SCR_EGameModeState.BRIEFING)
			return; // off, or briefing ended during the stagger/delay window
		PlayerController pc = GetGame().GetPlayerManager().GetPlayerController(playerId);
		if (!pc)
			return; // disconnected; the engine drops a closed connection's observers itself
		// Idempotent: drop any prior point (old slot) first so repeated calls - initial pass, slot change,
		// reconnect - never stack observers on one connection.
		int identity = pc.GetRplIdentity();
		RemovePreloadObserver_S(identity, playerId);
		PS_PlayableManager playableManager = PS_PlayableManager.GetInstance();
		RplId playableId = playableManager.GetPlayableByPlayer(playerId);
		if (playableId == RplId.Invalid())
			return; // no slot (spectator-to-be) -> nothing to preload
		RplComponent rpl = RplComponent.Cast(Replication.FindItem(playableId));
		if (!rpl)
			return;
		IEntity character = rpl.GetEntity();
		if (!character)
			return;
		vector pos = character.GetOrigin();
		InsertPreloadObserver_S(identity, playerId, pos);
	}

	// Slot changed during briefing (a player re-picked, or a reconnect re-applied their slot): move that
	// player's preload observer to the new slot for their CURRENT connection.
	void OnSlotChangePreload(int playerId, RplId playableId)
	{
		PreloadObserverForPlayer_S(playerId);
	}

	void RemoveBriefingPreloadObservers()
	{
		array<int> playerIds = new array<int>();
		GetGame().GetPlayerManager().GetPlayers(playerIds);
		int removed = 0;
		foreach (int playerId : playerIds)
		{
			PlayerController pc = GetGame().GetPlayerManager().GetPlayerController(playerId);
			if (!pc)
				continue;
			int identity = pc.GetRplIdentity();
			if (m_aPreloadObservers.Contains(identity))
			{
				RemovePreloadObserver_S(identity, playerId);
				removed++;
			}
		}
		int leaked = m_aPreloadObservers.Count();
		Print(string.Format("[PS_Preload][SERVER] GAME teardown: removed=%1 for connected players, LEAKED=%2 (inserted but player gone; engine reclaims a closed connection's observers), engineTotal=%3",
			removed, leaked, GetEngineMPObserverCount()), LogLevel.NORMAL);
		if (leaked > 0)
		{
			// Best-effort drop of orphaned (disconnected) entries so our tracking + the engine agree.
			foreach (int orphan : m_aPreloadObservers)
				RplComponent.RemoveMPObserver(orphan);
			m_aPreloadObservers.Clear();
		}
	}

	// --- Briefing-preload MPObserver bookkeeping + leak instrumentation (server) ---
	// m_aPreloadObservers tracks the connection identities that currently hold a preload observer, so the
	// GAME teardown can report any inserted-but-never-removed-by-us (= their player disconnected) = the leak
	// signal. Server actions tagged [PS_Preload][SERVER]; client reference counts tagged [CLIENT].
	void InsertPreloadObserver_S(int identity, int playerId, vector pos)
	{
		RplComponent.InsertMPObserver(identity, pos[0], pos[2]);
		if (!m_aPreloadObservers.Contains(identity))
			m_aPreloadObservers.Insert(identity);
		Print(string.Format("[PS_Preload][SERVER] +observer player=%1 conn=%2 at (%3, %4) | active=%5 engineTotal=%6",
			playerId, identity, pos[0], pos[2], m_aPreloadObservers.Count(), GetEngineMPObserverCount()), LogLevel.NORMAL);
	}

	void RemovePreloadObserver_S(int identity, int playerId)
	{
		RplComponent.RemoveMPObserver(identity);
		bool had = m_aPreloadObservers.Contains(identity);
		m_aPreloadObservers.RemoveItem(identity);
		if (had)
			Print(string.Format("[PS_Preload][SERVER] -observer player=%1 conn=%2 | active=%3",
				playerId, identity, m_aPreloadObservers.Count()), LogLevel.NORMAL);
	}

	int GetEngineMPObserverCount()
	{
		ChimeraWorld world = ChimeraWorld.CastFrom(GetGame().GetWorld());
		if (!world)
			return -1;
		array<vector> observers = {};
		return world.GetMPObservers(observers);
	}

	// Client reference snapshot (CallLater'd from OnGameStateChanged): logs THIS machine's engine observer
	// count. InsertMPObserver is a SERVER op, so the authoritative create/delete/leak data is the [SERVER]
	// log; this is the client's local view for cross-reference.
	void LogClientObserverCountLater(string tag)
	{
		Print(string.Format("[PS_Preload][CLIENT] %1: local engine MPObservers=%2", tag, GetEngineMPObserverCount()), LogLevel.NORMAL);
	}

	// Switch to next game state
	// Debounce: if multiple admins send "/adv" in the same ~100ms window, both RPCs arrive at
	// the server before the first one's SetGameModeState takes effect. The second call would
	// re-enter the same case (e.g. BRIEFING → StartGame twice). Use a wall-clock cooldown
	// to drop the duplicate, matching the m_bFreezeEndTriggered pattern FreezeTimerEnd uses.
	protected float m_fLastAdvanceTime = 0;
	protected int m_iLastAdvAdminPlayerId = -1;
	protected float m_fLastAdvAdminTime = -10000.0;
	protected const float ADMIN_INTERLOCK_TIMEOUT_MS = 5000.0;

	// Manual requests share a server-owned interlock; automatic transitions use AdvanceGameState.
	void AdvanceGameState_S(int callerPlayerId, SCR_EGameModeState state)
	{
		if (!Replication.IsServer() || !GetGame().GetPlayerManager())
			return;
		if (callerPlayerId <= 0 || !SCR_Global.IsAdmin(callerPlayerId))
			return;

		SCR_EGameModeState currentState = GetState();
		switch (currentState)
		{
			case SCR_EGameModeState.PREGAME:
			case SCR_EGameModeState.SLOTSELECTION:
			case SCR_EGameModeState.CUTSCENE:
			case SCR_EGameModeState.BRIEFING:
			case SCR_EGameModeState.GAME:
			case SCR_EGameModeState.DEBRIEFING:
				break;
			default:
				return;
		}
		if (state != SCR_EGameModeState.NULL && state != currentState)
			return;

		float now = GetGame().GetWorld().GetWorldTime();
		if (now - m_fLastAdvanceTime < 100.0)
			return;

		if (m_iLastAdvAdminPlayerId > 0 && callerPlayerId != m_iLastAdvAdminPlayerId && now - m_fLastAdvAdminTime < ADMIN_INTERLOCK_TIMEOUT_MS)
		{
			PrintFormat("[PS_GameModeCoop] /adv blocked: admin %1 locked by admin %2 (%3ms ago)",
				callerPlayerId, m_iLastAdvAdminPlayerId, now - m_fLastAdvAdminTime);
			return;
		}

		if (currentState == SCR_EGameModeState.GAME && !IsFreezeTimeEnd())
		{
			TryAdminFreezeEnd_S(callerPlayerId);
			return;
		}

		m_iLastAdvAdminPlayerId = callerPlayerId;
		m_fLastAdvAdminTime = now;
		AdvanceGameState(state);
	}

	void TryAdminFreezeEnd_S(int callerPlayerId)
	{
		if (!Replication.IsServer() || !GetGame().GetPlayerManager())
			return;
		if (callerPlayerId <= 0 || !SCR_Global.IsAdmin(callerPlayerId))
			return;
		if (GetState() != SCR_EGameModeState.GAME)
			return;

		PS_FreezeManager freezeManager = PS_FreezeManager.GetInstance();
		if (!freezeManager || freezeManager.GetFreezePhase() != PS_EFreezePhase.ORDINARY)
			return;

		float now = GetGame().GetWorld().GetWorldTime();
		if (m_iLastAdvAdminPlayerId > 0 && callerPlayerId != m_iLastAdvAdminPlayerId && now - m_fLastAdvAdminTime < ADMIN_INTERLOCK_TIMEOUT_MS)
		{
			PrintFormat("[PS_GameModeCoop] /fte blocked: admin %1 locked by admin %2 (%3ms ago)",
				callerPlayerId, m_iLastAdvAdminPlayerId, now - m_fLastAdvAdminTime);
			return;
		}

		m_iLastAdvAdminPlayerId = callerPlayerId;
		m_fLastAdvAdminTime = now;
		FreezeTimerEnd();
	}

	void AdvanceGameState(SCR_EGameModeState oldState)
	{
		if (!Replication.IsServer())
			return;
		if (m_bResumePending)
			return;

		float now = GetGame().GetWorld().GetWorldTime();
		if (now - m_fLastAdvanceTime < 100)
		{
			Print(string.Format("[PS_GameModeCoop] AdvanceGameState: blocked rapid duplicate call (dt=%1ms)", now - m_fLastAdvanceTime));
			return;
		}
		m_fLastAdvanceTime = now;

		SCR_EGameModeState state = GetState();
		if (oldState != SCR_EGameModeState.NULL && oldState != state) return;
		switch (state)
		{
			case SCR_EGameModeState.PREGAME:
				SetGameModeState(SCR_EGameModeState.SLOTSELECTION);
				break;
			/**
			 * @issue BUG-115
			 * @cause Missing PS_CutsceneManager with m_bShowCutscene blocked SLOTSELECTION advance in AdvanceGameState_S or threw VME in AdvanceGameState.
			 * @solution Check m_CutsceneManager inside AdvanceGameState and fall back to BRIEFING with an error log when absent.
			 */
			case SCR_EGameModeState.SLOTSELECTION:
				if (m_bShowCutscene)
				{
					if (m_CutsceneManager)
					{
						SetGameModeState(SCR_EGameModeState.CUTSCENE);
						GetGame().GetCallqueue().CallLater(AdvanceGameState, m_CutsceneManager.GetCutsceneTime() + 400, false, SCR_EGameModeState.CUTSCENE);
						if (RplSession.Mode() == RplMode.Dedicated)
							PS_CutsceneManager.GetInstance().RunCutscene(0);
					}
					else
					{
						Print("[PS_GameModeCoop] m_bShowCutscene is enabled but PS_CutsceneManager is missing; falling back to BRIEFING.", LogLevel.ERROR);
						SetGameModeState(SCR_EGameModeState.BRIEFING);
					}
				}
				else
					SetGameModeState(SCR_EGameModeState.BRIEFING);
				break;
			case SCR_EGameModeState.CUTSCENE:
				SetGameModeState(SCR_EGameModeState.BRIEFING);
				break;
			case SCR_EGameModeState.BRIEFING:
				StartGame();
				break;
			case SCR_EGameModeState.GAME:
				SetGameModeState(SCR_EGameModeState.DEBRIEFING);
				break;
			case SCR_EGameModeState.DEBRIEFING:
				SetGameModeState(SCR_EGameModeState.POSTGAME);
				break;
			case SCR_EGameModeState.POSTGAME:
				break;
		}
		OpenCurrentMenuOnClients();
	}

	void StartGame()
	{
		m_iReconnectTime = m_iReconnectTimeAfterBriefing;
		if (m_bReserveSlots)
			ReserveSlots();

		if (m_bDefenseRotation)
			PS_DefenseRotationSnapshot_S();

		PS_PlayableManager playableManager = PS_PlayableManager.GetInstance();
		// Delete admin-closed (-2) characters and locked vehicles IMMEDIATELY at the
		// BRIEFING → GAME transition, before freeze time starts. Unassigned slots are left
		// alive so players can still pick them during the freeze window.
		if (playableManager)
			playableManager.RemoveRedundantUnits(true);
		StartGameMode();

		PS_FreezeManager freezeManager = PS_FreezeManager.Cast(FindComponent(PS_FreezeManager));
		if (Replication.IsServer() && freezeManager)
		{
			freezeManager.GetOnFreezeEnded().Remove(OnFreezeTimeEnded_Internal);
			freezeManager.GetOnFreezeEnded().Insert(OnFreezeTimeEnded_Internal);
			freezeManager.StartFreeze_S();
		}

		if (Replication.IsServer())
		{
			m_bStartupBatchDispatched = true;
			AllowSavesIfReady_S();
		}
	}

	void OnFreezeTimeEnded_Internal()
	{
		if (!Replication.IsServer())
			return;

		m_fGameStartTime = GetGame().GetWorld().GetWorldTime();
		m_fGameStartElapsedTime = GetElapsedTime();
		Replication.BumpMe();
		if (m_bDisableBuildingModeAfterFreezeTime)
			DisableBuildingMode();
		PS_PlayableManager playableManager = PS_PlayableManager.GetInstance();
		if (playableManager)
			playableManager.RemoveRedundantUnits();
	}

	void ReserveSlots()
	{
		if (!Replication.IsServer())
			return;

		PS_SlotsReserver slotsReserver = PS_SlotsReserver.Cast(FindComponent(PS_SlotsReserver));
		PS_PlayableManager playableManager = PS_PlayableManager.GetInstance();

		array<string> GUIDs = {};
		map<RplId, ref PS_PlayableContainer> playables = playableManager.GetPlayables();
		foreach (RplId id, PS_PlayableContainer playable : playables)
		{
			int playerId = playableManager.GetPlayerByPlayable(id);
			if (playerId <= 0)
				continue;

			string GUID = GetGame().GetBackendApi().GetPlayerIdentityId(playerId);
			GUIDs.Insert(GUID);
		}

		slotsReserver.AddGUIDs(GUIDs);
		slotsReserver.SetEnabled(true);
	}

	void DisableBuildingMode()
	{
		SCR_EditorManagerCore editorManagerCore = SCR_EditorManagerCore.Cast(SCR_EditorManagerCore.GetInstance(SCR_EditorManagerCore));
		array<int> outPlayers = {};
		GetGame().GetPlayerManager().GetAllPlayers(outPlayers);
		foreach (int player : outPlayers)
		{
			SCR_EditorManagerEntity editorManager = editorManagerCore.GetEditorManager(player);
			if (editorManager)
				editorManager.SetCanOpen(false, EEditorCanOpen.ALIVE);
		}
	}

	// ------------------------------------------ Global flags ------------------------------------------
	bool IsFreezeTimeEnd()
	{
		PS_FreezeManager freezeManager = PS_FreezeManager.GetInstance();
		if (freezeManager)
			return freezeManager.IsFreezeTimeEnd();

		return true;
	}
	
	bool IsDisableTimeEnd()
	{
		PS_FreezeManager freezeManager = PS_FreezeManager.GetInstance();
		if (freezeManager)
			return freezeManager.IsDisableTimeEnd();

		return true;
	}

	bool IsHardFreezeActive()
	{
		PS_FreezeManager freezeManager = PS_FreezeManager.GetInstance();
		if (freezeManager)
			return freezeManager.IsHardFreezeActive();

		return false;
	}

	int GetDisableTime()
	{
		return GetHardFreezeTime();
	}

	int GetHardFreezeTime()
	{
		if (m_iHardFreezeTime > 0)
			return m_iHardFreezeTime;
		if (m_iDisableTime > 0)
			return m_iDisableTime;
		return m_iHardFreezeTime;
	}

	void SetHardFreezeTime(int hardFreezeTime)
	{
		m_iHardFreezeTime = hardFreezeTime;
	}

	override void EOnFrame(IEntity owner, float timeSlice)
	{
		if (!Replication.IsServer() && m_fTimeElapsed != m_fLastSeenElapsed)
			m_fHeldElapsed = m_fTimeElapsed;

		super.EOnFrame(owner, timeSlice);

		if (IsHardFreezeActive() && GetState() == SCR_EGameModeState.GAME)
			m_fTimeElapsed = m_fHeldElapsed;
		else
			m_fHeldElapsed = m_fTimeElapsed;
		m_fLastSeenElapsed = m_fTimeElapsed;
	}

	override protected void SetLocalControls(bool enabled)
	{
		bool held = IsHardFreezeActive();
		if (PS_InputLock.IsLocked() || held)
			enabled = false;

		super.SetLocalControls(enabled);
		PS_InputLock.EnforceView(held);

		if (!enabled)
			return;

		PS_FreezeManager freezeManager = PS_FreezeManager.GetInstance();
		if (!freezeManager || freezeManager.GetFreezePhase() != PS_EFreezePhase.ORDINARY)
			return;

		PlayerController playerController = GetGame().GetPlayerController();
		if (!playerController)
			return;

		PS_PlayableControllerComponent playableControllerComponent = PS_PlayableControllerComponent.Cast(playerController.FindComponent(PS_PlayableControllerComponent));
		if (!playableControllerComponent || !playableControllerComponent.IsOutFreezeTime())
			return;

		ChimeraCharacter character = ChimeraCharacter.Cast(playerController.GetControlledEntity());
		if (!character)
			return;

		SCR_DamageManagerComponent damageManager = SCR_DamageManagerComponent.Cast(character.FindComponent(SCR_DamageManagerComponent));
		if (!damageManager || damageManager.GetState() == EDamageState.DESTROYED)
			return;

		CharacterControllerComponent characterController = character.GetCharacterController();
		if (characterController)
			characterController.SetDisableMovementControls(true);

		Vehicle vehicle = Vehicle.Cast(character.GetRootParent());
		if (vehicle)
		{
			CarControllerComponent car = CarControllerComponent.Cast(vehicle.FindComponent(CarControllerComponent));
			if (car)
			{
				car.CancelStart();
				if (car.IsEngineOn())
				{
					car.Shutdown();
					car.StopEngine(false);
				}
				car.SetPersistentHandBrake(true);
			}

			TrackedControllerComponent tracked = TrackedControllerComponent.Cast(vehicle.FindComponent(TrackedControllerComponent));
			if (tracked)
			{
				tracked.CancelStart();
				if (tracked.IsEngineOn())
				{
					tracked.Shutdown();
					tracked.StopEngine(false);
				}
			}

			HelicopterControllerComponent heli = HelicopterControllerComponent.Cast(vehicle.FindComponent(HelicopterControllerComponent));
			if (heli)
			{
				heli.SetPersistentWheelBrake(true);
				if (!heli.GetAutohoverEnabled())
					heli.SetAutohoverEnabled(true);
			}
		}
	}

	void UpdateLocalControls_C()
	{
		SetLocalControls(GetAllowControls());
	}

	void ~PS_GameModeCoop()
	{
		PS_InputLock.ResetStatic();
	}
	
	bool IsFreezeTimeShootingForbiden()
	{
		return m_bFreezeTimeShootingForbiden;
	}

	bool IsAdminMode()
	{
		return m_bAdminMode;
	}

	bool GetSpectatorFactionLock()
	{
		if (!m_SpectatorFactionLock)
			return false;

		PlayerController pc = GetGame().GetPlayerController();
		if (!pc)
			return true;

		int playerId = pc.GetPlayerId();
		if (SCR_Global.IsAdmin(playerId))
			return false;

		PS_PlayableManager playableManager = PS_PlayableManager.GetInstance();
		if (playableManager)
		{
			FactionKey faction = playableManager.GetSlotFactionForPlayer(playerId);
			if (faction.IsEmpty())
				faction = playableManager.GetPlayerFactionKeyRemembered(playerId);
			if (faction.IsEmpty())
				return false;
		}

		return true;
	}

	bool IsSpectatorFactionLockEnabled()
	{
		return m_SpectatorFactionLock;
	}

	void SetSpectatorFactionLock(bool spectatorFactionLock, int playerId)
	{
		if (!Replication.IsServer() || !PS_FirstPersonAccess.IsPrivileged(playerId))
			return;

		RPC_SetSpectatorFactionLock(spectatorFactionLock);
		Rpc(RPC_SetSpectatorFactionLock, spectatorFactionLock);
	}

	[RplRpc(RplChannel.Reliable, RplRcver.Broadcast)]
	protected void RPC_SetSpectatorFactionLock(bool spectatorFactionLock)
	{
		m_SpectatorFactionLock = spectatorFactionLock;
	}

	bool GetDisablePlayablesStreaming()
	{
		// HARD-DISABLED (flood fix). Force-streaming every playable (rpl.EnableStreaming(false) in
		// PS_PlayableComponent.AddToListWrap) made all ~128 playables ALWAYS-RELEVANT to all ~78 clients
		// on the Podval server = the Replication Flooded/Stalled kick storm. Returning false unconditionally
		// puts playables back on default NDS distance culling (matching the working reference lobbies),
		// regardless of what the m_bDisablePlayablesStreaming attribute is set to.
		//
		// The attribute field is KEPT so QuickTvT's server prefab and the world layers that still set
		// m_bDisablePlayablesStreaming compile/load with no dangling property. To re-enable later, just
		// `return m_bDisablePlayablesStreaming;` again. Spectators still see the action via the separate
		// m_bSpectatorStreamingObserver (GetSpectatorStreamingObserver) per-connection observer path.
		return false;
	}

	bool GetSpectatorStreamingObserver()
	{
		// HARD-DISABLED. The per-connection MPObserver spectator streaming it gated was removed (see
		// PS_PlayableControllerComponent "Spectator streaming observer: REMOVED") - it was the only
		// spectator-streaming mechanism among the reference lobbies (Echo/LiteLobby use none) and the main
		// remaining Replication Flooded/Stalled lever. Returns false regardless of the attribute; the
		// m_bSpectatorStreamingObserver field is KEPT only so prefabs/world layers that set it still load.
		return false;
	}

	bool IsChatDisabled()
	{
		return m_bDisableChat;
	}

	bool GetDisableVanillaGroupMenu()
	{
		return m_bDisableVanillaGroupMenu;
	}

	bool IsFactionLockMode()
	{
		return m_bFactionLock;
	}
	
	bool IsArmaVisionDisabled()
	{
		return m_bDisableArmaVision;
	}
	
	bool AllowAiSpotReports()
	{
		return m_bAllowAiSpotReports;
	}

	bool GetDisableBuildingModeAfterFreezeTime()
	{
		return m_bDisableBuildingModeAfterFreezeTime;
	}

	bool GetSquadLeaderKickSlot()
	{
		return m_bSquadLeaderKickSlot;
	}
	void SetSquadLeaderKickSlot(bool squadLeaderKickSlot)
	{
		RPC_SetSquadLeaderKickSlot(squadLeaderKickSlot);
		Rpc(RPC_SetSquadLeaderKickSlot, squadLeaderKickSlot);
	}
	[RplRpc(RplChannel.Reliable, RplRcver.Broadcast)]
	void RPC_SetSquadLeaderKickSlot(bool squadLeaderKickSlot)
	{
		m_bSquadLeaderKickSlot = squadLeaderKickSlot;
	}

	bool GetSquadLeaderKickSlotOnBriefing()
	{
		return m_bSquadLeaderKickSlotOnBriefing;
	}
	void SetSquadLeaderKickSlotOnBriefing(bool squadLeaderKickSlotOnBriefing)
	{
		RPC_SetSquadLeaderKickSlotOnBriefing(squadLeaderKickSlotOnBriefing);
		Rpc(RPC_SetSquadLeaderKickSlotOnBriefing, squadLeaderKickSlotOnBriefing);
	}
	[RplRpc(RplChannel.Reliable, RplRcver.Broadcast)]
	void RPC_SetSquadLeaderKickSlotOnBriefing(bool squadLeaderKickSlotOnBriefing)
	{
		m_bSquadLeaderKickSlotOnBriefing = squadLeaderKickSlotOnBriefing;
	}

	bool GetPublicCommandBriefing()
	{
		return m_bPublicCommandBriefing;
	}
	void SetPublicCommandBriefing(bool publicCommandBriefing)
	{
		RPC_SetPublicCommandBriefing(publicCommandBriefing);
		Rpc(RPC_SetPublicCommandBriefing, publicCommandBriefing);
	}
	[RplRpc(RplChannel.Reliable, RplRcver.Broadcast)]
	void RPC_SetPublicCommandBriefing(bool publicCommandBriefing)
	{
		m_bPublicCommandBriefing = publicCommandBriefing;
	}

	bool GetMarkersOnlyOnBriefing()
	{
		return m_bMarkersOnlyOnBriefing;
	}
	void SetMarkersOnlyOnBriefing(bool markersOnlyOnBriefing)
	{
		RPC_SetMarkersOnlyOnBriefing(markersOnlyOnBriefing);
		Rpc(RPC_SetMarkersOnlyOnBriefing, markersOnlyOnBriefing);
	}
	[RplRpc(RplChannel.Reliable, RplRcver.Broadcast)]
	void RPC_SetMarkersOnlyOnBriefing(bool markersOnlyOnBriefing)
	{
		m_bMarkersOnlyOnBriefing = markersOnlyOnBriefing;
	}

	bool GetDisableLeaderSquadMarkers()
	{
		return m_bRemoveSquadMarkers;
	}
	void SetDisableLeaderSquadMarkers(bool disableLeaderSquadMarkers)
	{
		RPC_SetDisableLeaderSquadMarkers(disableLeaderSquadMarkers);
		Rpc(RPC_SetDisableLeaderSquadMarkers, disableLeaderSquadMarkers);
	}
	[RplRpc(RplChannel.Reliable, RplRcver.Broadcast)]
	void RPC_SetDisableLeaderSquadMarkers(bool disableLeaderSquadMarkers)
	{
		m_bRemoveSquadMarkers = disableLeaderSquadMarkers;
	}

	bool IsBriefingSquadRosterEnabled()
	{
		return m_bBriefingSquadRosterPage;
	}

	bool IsBriefingSquadRosterVisible()
	{
		if (!m_bBriefingSquadRosterPage)
			return false;

		if (m_aHideSquadRosterOnStates && m_aHideSquadRosterOnStates.Contains(GetState()))
			return false;

		return true;
	}

	int GetSquadRosterPageOrder()
	{
		return m_iSquadRosterPageOrder;
	}

	bool IsBriefingUniformsEnabled()
	{
		return m_bBriefingUniformsPage;
	}

	bool IsBriefingUniformsVisible()
	{
		if (!m_bBriefingUniformsPage)
			return false;

		if (m_aHideUniformsOnStates && m_aHideUniformsOnStates.Contains(GetState()))
			return false;

		return true;
	}

	int GetUniformsPageOrder()
	{
		return m_iUniformsPageOrder;
	}

	bool GetSpectatorFirstPerson()
	{
		return m_bSpectatorFirstPerson || m_SpectatorFirstPersonLock;
	}
	void SetSpectatorFirstPerson(bool spectatorFirstPerson)
	{
		RPC_SetSpectatorFirstPerson(spectatorFirstPerson);
		Rpc(RPC_SetSpectatorFirstPerson, spectatorFirstPerson);
	}
	[RplRpc(RplChannel.Reliable, RplRcver.Broadcast)]
	void RPC_SetSpectatorFirstPerson(bool spectatorFirstPerson)
	{
		m_bSpectatorFirstPerson = spectatorFirstPerson;

		if (GetSpectatorFirstPerson())
			return;

		// every client drops its own stream; the free camera it returns to is the one it already had
		if (PS_FirstPersonSpectatorView.IsSpectateActive())
			PS_FirstPersonSpectatorView.GetInstance().Stop();
	}

	bool GetSpectatorFirstPersonLock()
	{
		return m_SpectatorFirstPersonLock;
	}

	void SetSpectatorFirstPersonLock(bool spectatorFirstPersonLock, int playerId)
	{
		if (!Replication.IsServer() || !PS_FirstPersonAccess.IsPrivileged(playerId))
			return;

		RPC_SetSpectatorFirstPersonLock(spectatorFirstPersonLock);
		Rpc(RPC_SetSpectatorFirstPersonLock, spectatorFirstPersonLock);
	}

	[RplRpc(RplChannel.Reliable, RplRcver.Broadcast)]
	protected void RPC_SetSpectatorFirstPersonLock(bool spectatorFirstPersonLock)
	{
		m_SpectatorFirstPersonLock = spectatorFirstPersonLock;

		if (PS_SpectatorMenu.s_SpectatorMenu)
			PS_SpectatorMenu.s_SpectatorMenu.OnSpectatorFirstPersonLockChanged(spectatorFirstPersonLock);

		if (GetSpectatorFirstPerson())
			return;

		if (PS_FirstPersonSpectatorView.IsSpectateActive())
			PS_FirstPersonSpectatorView.GetInstance().Stop();
	}


	// Global flags set
	void FactionLockSwitch()
	{
		m_bFactionLock = !m_bFactionLock;
		Rpc(RPC_SetFactionLock, m_bFactionLock);
	}
	[RplRpc(RplChannel.Reliable, RplRcver.Broadcast)]
	void RPC_SetFactionLock(bool factionLock)
	{
		m_bFactionLock = factionLock;
	}

	// ------------------------------------------ Global variables ------------------------------------------
	int GetFreezeTime()
	{
		return m_iFreezeTime;
	}
	void SetFreezeTime(int freezeTime)
	{
		m_iFreezeTime = freezeTime;
		PS_FreezeManager freezeManager = PS_FreezeManager.GetInstance();
		if (freezeManager)
			freezeManager.SetFreezeTime_S(freezeTime);

		RPC_SetFreezeTime(freezeTime);
		Rpc(RPC_SetFreezeTime, freezeTime);
	}
	[RplRpc(RplChannel.Reliable, RplRcver.Broadcast)]
	void RPC_SetFreezeTime(int freezeTime)
	{
		m_iFreezeTime = freezeTime;
	}
	
	float GetGameStartTime()
	{
		return m_fGameStartTime;
	}

	float GetGameStartElapsedTime()
	{
		return m_fGameStartElapsedTime;
	}

	int GetReconnectTime()
	{
		return m_iReconnectTime;
	}
	void SetReconnectTime(int availableReconnectTime)
	{
		RPC_SetReconnectTime(availableReconnectTime);
		Rpc(RPC_SetReconnectTime, availableReconnectTime);
	}
	[RplRpc(RplChannel.Reliable, RplRcver.Broadcast)]
	void RPC_SetReconnectTime(int availableReconnectTime)
	{
		m_iReconnectTime = availableReconnectTime;
	}

	bool GetRemoveRedundantUnits()
	{
		return m_bRemoveRedundantUnits;
	}
	void SetRemoveRedundantUnits(bool killRedundantUnits)
	{
		RPC_SetRemoveRedundantUnits(killRedundantUnits);
		Rpc(RPC_SetRemoveRedundantUnits, killRedundantUnits);
	}
	[RplRpc(RplChannel.Reliable, RplRcver.Broadcast)]
	void RPC_SetRemoveRedundantUnits(bool killRedundantUnits)
	{
		m_bRemoveRedundantUnits = killRedundantUnits;
	}

	bool GetCanOpenLobbyInGame()
	{
		return m_bTeamSwitch;
	}
	void SetCanOpenLobbyInGame(bool canOpenLobbyInGame)
	{
		RPC_SetCanOpenLobbyInGame(canOpenLobbyInGame);
		Rpc(RPC_SetCanOpenLobbyInGame, canOpenLobbyInGame);
	}
	[RplRpc(RplChannel.Reliable, RplRcver.Broadcast)]
	void RPC_SetCanOpenLobbyInGame(bool canOpenLobbyInGame)
	{
		m_bTeamSwitch = canOpenLobbyInGame;
	}

	/**
	 * @issue BUG-113
	 * @cause m_bMarkersOnlyOnBriefing and m_bRemoveSquadMarkers were omitted from JIP RplSave/RplLoad.
	 * @solution Append both booleans symmetrically at the end of RplSave and RplLoad.
	 */
	// ------------------------------------------ JIP Replication ------------------------------------------
	override bool RplSave(ScriptBitWriter writer)
	{
		writer.WriteBool(m_bFactionLock);
		writer.WriteInt(m_iFreezeTime);
		writer.WriteInt(m_iReconnectTime);
		writer.WriteBool(m_bMarkersOnlyOnBriefing);
		writer.WriteBool(m_bRemoveSquadMarkers);
		writer.WriteBool(m_bDefenseRotation);
		writer.WriteInt(m_iDefenseRotationCooldownMs);
		writer.WriteBool(m_bSpectatorFirstPerson);
		writer.WriteBool(m_SpectatorFirstPersonLock);
		writer.WriteBool(m_SpectatorFactionLock);
		writer.WriteBool(m_bSquadLeaderKickSlot);
		writer.WriteBool(m_bSquadLeaderKickSlotOnBriefing);
		writer.WriteBool(m_bPublicCommandBriefing);

		return true;
	}

	override bool RplLoad(ScriptBitReader reader)
	{
		reader.ReadBool(m_bFactionLock);
		reader.ReadInt(m_iFreezeTime);
		reader.ReadInt(m_iReconnectTime);
		reader.ReadBool(m_bMarkersOnlyOnBriefing);
		reader.ReadBool(m_bRemoveSquadMarkers);
		reader.ReadBool(m_bDefenseRotation);
		reader.ReadInt(m_iDefenseRotationCooldownMs);
		reader.ReadBool(m_bSpectatorFirstPerson);
		reader.ReadBool(m_SpectatorFirstPersonLock);
		reader.ReadBool(m_SpectatorFactionLock);
		reader.ReadBool(m_bSquadLeaderKickSlot);
		reader.ReadBool(m_bSquadLeaderKickSlotOnBriefing);
		reader.ReadBool(m_bPublicCommandBriefing);

		return true;
	}

	// ------------------------------------------ Session Persistence ------------------------------------------
	protected void InitSessionSaves_S()
	{
		m_bGameStarted = true;
		SaveGameManager saveManager = GetGame().GetSaveGameManager();
		if (!saveManager)
			return;

		m_iInitialSaveTypes = saveManager.GetEnabledSaveTypes();

		SCR_PersistenceSystem scripted = SCR_PersistenceSystem.GetScriptedInstance();
		if (scripted)
		{
			scripted.GetOnBeforeSave().Remove(OnBeforeSnapshot_S);
			scripted.GetOnAfterSave().Remove(OnAfterSnapshot_S);
			scripted.GetOnBeforeSave().Insert(OnBeforeSnapshot_S);
			scripted.GetOnAfterSave().Insert(OnAfterSnapshot_S);
		}

		if (!m_bSessionSaves)
		{
			saveManager.SetSavingAllowed(false);
			saveManager.SetEnabledSaveTypes(0);
			return;
		}

		// Nothing before GAME is worth a snapshot; the phase gate opens it.
		saveManager.SetSavingAllowed(false);

		if (m_iInitialSaveTypes == 0)
			Print("[PS_Lobby] Session saves: save types are unticked on the mission header", LogLevel.WARNING);

		PersistenceSystem persistence = PersistenceSystem.GetInstance();
		if (!persistence)
			Print("[PS_Lobby] Session saves: mission header names no lobby systems config", LogLevel.WARNING);
		else if (!persistence.FindCollection("PS_Lobby"))
			Print("[PS_Lobby] Session saves: systems config is missing PS_Lobby collection", LogLevel.WARNING);

		SaveGame activeSave = saveManager.GetActiveSave();
		if (!activeSave)
		{
			Print("[PS_Lobby] Resume: no snapshot loaded", LogLevel.NORMAL);
			return;
		}

		m_bResumeBegun = true;
		m_bResumePending = true;

		int year, month, day, hour, minute, second;
		activeSave.GetSavePointCreatedLocalDateTime(year, month, day, hour, minute, second);
		Print(string.Format("[PS_Lobby] Resume: snapshot %1 %2-%3-%4 %5:%6:%7 active",
			activeSave.GetId(), year, month.ToString(2), day.ToString(2),
			hour.ToString(2), minute.ToString(2), second.ToString(2)), LogLevel.NORMAL);

		if (!persistence)
		{
			RefuseResume_S("persistence system missing during resume");
			return;
		}

		if (persistence.GetState() >= EPersistenceSystemState.ACTIVE)
			StartResumeDeadline_S();
		else if (scripted)
			scripted.GetOnStateChanged().Insert(OnPersistenceStateChanged_S);
	}

	protected void OnPersistenceStateChanged_S(EPersistenceSystemState oldState, EPersistenceSystemState newState)
	{
		if (newState != EPersistenceSystemState.ACTIVE)
			return;

		SCR_PersistenceSystem scripted = SCR_PersistenceSystem.GetScriptedInstance();
		if (scripted)
			scripted.GetOnStateChanged().Remove(OnPersistenceStateChanged_S);

		if (m_bResumePending)
			StartResumeDeadline_S();
	}

	protected void StartResumeDeadline_S()
	{
		if (!Replication.IsServer() || !m_bResumePending)
			return;

		if (m_sResumeFailure != "")
		{
			RefuseResume_S(m_sResumeFailure);
			return;
		}

		if (!m_ResumeRecord)
		{
			RefuseResume_S("no lobby record in the snapshot");
			return;
		}

		m_fResumeDeadline = GetGame().GetWorld().GetWorldTime() + 10000.0;
		GetGame().GetCallqueue().Remove(ResumeCheck_S);
		GetGame().GetCallqueue().CallLater(ResumeCheck_S, 250, true);
		ResumeCheck_S();
	}

	void ReportResumeFailure_S(string cause)
	{
		if (!Replication.IsServer())
			return;
		if (m_sResumeFailure == "")
			m_sResumeFailure = cause;
		if (m_bResumePending)
			RefuseResume_S(cause);
	}

	void SetResumeRecord_S(PS_SessionRecord record)
	{
		if (!Replication.IsServer() || !record)
			return;

		m_ResumeRecord = record;
		m_aPendingResumedBodies.Clear();

		PersistenceSystem persistence = PersistenceSystem.GetInstance();
		if (!persistence)
			return;

		foreach (PS_SlotRecord slot : record.slots)
		{
			if (!slot || slot.body.IsNull())
				continue;
			// Track expected bodies until BeginResume + ResumeTick completes RegisterPlayable.
			IEntity existing = IEntity.Cast(persistence.FindById(slot.body));
			if (existing)
			{
				RplComponent rpl = RplComponent.Cast(existing.FindComponent(RplComponent));
				if (rpl && rpl.Id() != RplId.Invalid())
				{
					m_aPendingResumedBodies.Insert(rpl.Id());
					continue;
				}
			}
			// Fallback: track slot index hash if RplId not yet bound; ResumeCheck_S also verifies count.
		}
	}

	void NotifyResumedBodyReady_S(RplId bodyId)
	{
		if (!Replication.IsServer() || bodyId == RplId.Invalid())
			return;
		m_aPendingResumedBodies.RemoveItem(bodyId);
		if (m_bResumePending)
			ResumeCheck_S();
	}

	protected void ResumeCheck_S()
	{
		if (!Replication.IsServer() || !m_bResumePending || m_bResumeRefused)
		{
			GetGame().GetCallqueue().Remove(ResumeCheck_S);
			return;
		}

		if (m_sResumeFailure != "")
		{
			RefuseResume_S(m_sResumeFailure);
			return;
		}

		if (!m_ResumeRecord)
		{
			RefuseResume_S("no lobby record in the snapshot");
			return;
		}

		PS_PlayableManager pm = PS_PlayableManager.GetInstance();
		if (!pm)
		{
			RefuseResume_S("playable manager missing");
			return;
		}

		int expectedSlots = m_ResumeRecord.slots.Count();
		int registeredSlots = pm.GetPlayables().Count();
		if (m_aPendingResumedBodies.IsEmpty() && registeredSlots >= expectedSlots)
		{
			GetGame().GetCallqueue().Remove(ResumeCheck_S);
			FinaliseResume_S();
			return;
		}

		if (GetGame().GetWorld().GetWorldTime() >= m_fResumeDeadline)
		{
			int missing = expectedSlots - registeredSlots;
			if (missing < 0)
				missing = 0;
			RefuseResume_S(string.Format("%1 body(ies) did not register in time (registered %2/%3)", missing, registeredSlots, expectedSlots));
		}
	}

	protected void FinaliseResume_S()
	{
		if (!Replication.IsServer() || m_bResumeRefused || !m_ResumeRecord)
			return;

		m_bResumeFinalising = true;
		PS_PlayableManager pm = PS_PlayableManager.GetInstance();
		PersistenceSystem persistence = PersistenceSystem.GetInstance();
		if (!pm || !persistence)
		{
			RefuseResume_S("playable manager or persistence missing");
			return;
		}

		// 1. Restore squad frequencies and custom names using any body belonging to that squad.
		foreach (PS_SquadRecord squadRec : m_ResumeRecord.squads)
		{
			if (!squadRec)
				continue;

			SCR_AIGroup targetGroup = PS_SquadRecord.Find(squadRec.name);
			if (!targetGroup)
				continue;

			SCR_AIGroup playerGroup = targetGroup.m_PlayersGroup;
			if (playerGroup)
			{
				if (squadRec.customName != "")
					playerGroup.SetCustomName(squadRec.customName, -1);
				if (squadRec.frequency > 0)
					playerGroup.SetRadioFrequency(squadRec.frequency);
			}
		}

		// 2. Seat resumed holders / admin locks and reserve GUIDs if m_bReserveSlots is active.
		array<string> reservedGuids = {};
		foreach (PS_SlotRecord slotRec : m_ResumeRecord.slots)
		{
			if (!slotRec || slotRec.body.IsNull())
				continue;

			IEntity body = IEntity.Cast(persistence.FindById(slotRec.body));
			if (!body)
			{
				RefuseResume_S(string.Format("slot %1 body missing at finalise", slotRec.name));
				return;
			}

			PS_PlayableComponent comp = PS_PlayableComponent.Cast(body.FindComponent(PS_PlayableComponent));
			if (!comp || comp.GetRplId() == RplId.Invalid())
			{
				RefuseResume_S(string.Format("slot %1 playable id missing at finalise", slotRec.name));
				return;
			}

			pm.SeatResumedHolder_S(comp.GetRplId(), slotRec.holderKey, slotRec.holderName, slotRec.factionKey, slotRec.pinned, slotRec.locked, slotRec.kia);
			if (slotRec.holderKey != "" && !reservedGuids.Contains(slotRec.holderKey))
				reservedGuids.Insert(slotRec.holderKey);
		}

		if (m_bReserveSlots && !reservedGuids.IsEmpty())
		{
			PS_SlotsReserver slotsReserver = PS_SlotsReserver.Cast(FindComponent(PS_SlotsReserver));
			if (slotsReserver)
			{
				slotsReserver.AddGUIDs(reservedGuids);
				slotsReserver.SetEnabled(true);
			}
		}

		// 3. Configure replay continuation BEFORE StartGameMode triggers OnGameStateChanged(GAME).
		if (m_ResumeRecord.replaySession != "")
		{
			typename replayType = "RR_ReplayRecorderComponent".ToType();
			if (replayType)
			{
				GenericComponent replayComp = GenericComponent.Cast(FindComponent(replayType));
				if (replayComp)
				{
					int unused;
					GetGame().GetScriptModule().Call(replayComp, "SetResumeSegment_S", false, unused, m_ResumeRecord.replaySession, m_ResumeRecord.replaySegment + 1);
				}
			}
		}

		m_iReconnectTime = m_iReconnectTimeAfterBriefing;

		// 4. Transition directly into GAME and restore mission clocks + scalars.
		m_bResumePending = false;
		StartGameMode();

		m_fTimeElapsed = m_ResumeRecord.elapsedSeconds;
		m_fGameStartTime = m_ResumeRecord.gameStartTime;
		m_fGameStartElapsedTime = m_ResumeRecord.gameStartElapsedTime;
		m_fResumedSnapshotTime = m_ResumeRecord.elapsedSeconds;
		if (m_ResumeRecord.missionEndDuration > 0)
		{
			m_iMissionEndDuration = m_ResumeRecord.missionEndDuration;
			m_fMissionEndStartedAt = m_ResumeRecord.missionEndStartedAt;
		}
		Replication.BumpMe();

		// 5. Engage indefinite Resume Hold in PS_FreezeManager.
		PS_FreezeManager freezeMgr = PS_FreezeManager.Cast(FindComponent(PS_FreezeManager));
		if (freezeMgr)
		{
			freezeMgr.GetOnFreezeEnded().Remove(OnFreezeTimeEnded_Internal);
			freezeMgr.GetOnFreezeEnded().Insert(OnFreezeTimeEnded_Internal);
			freezeMgr.StartResumeHold_S(
				m_ResumeRecord.hardFreezeRemaining,
				m_ResumeRecord.dayAdvance,
				m_ResumeRecord.freezePhase,
				m_ResumeRecord.freezeRemainingMs,
				m_ResumeRecord.freezeEndDeployed);
		}

		// 6. Restore StageTimer (e.g. QuickTvT GAME timer), KillList and MissionDataManager continuation.
		PS_StageTimerManager stageTimer = PS_StageTimerManager.GetInstance();
		if (stageTimer && m_ResumeRecord.stageTimerActive)
		{
			stageTimer.RestoreState_S(
				m_ResumeRecord.stageTimerActive,
				m_ResumeRecord.stageTimerPaused,
				m_ResumeRecord.stageTimerRemainingSec,
				m_ResumeRecord.stageElapsedSec);
		}

		PS_KillListManager killList = PS_KillListManager.GetInstance();
		if (killList)
			killList.RestoreKillHistory_S(m_ResumeRecord.killHistory);

		PS_MissionDataManager statsMgr = PS_MissionDataManager.GetInstance();
		if (statsMgr && m_ResumeRecord.stats)
			statsMgr.ResumeRecording_S(m_ResumeRecord.stats);

		// 7. Open game menu and claim slots for players already connected during loading.
		OpenCurrentMenuOnClients();

		SCR_MapMarkerManagerComponent markerMgr = SCR_MapMarkerManagerComponent.GetInstance();
		if (markerMgr)
			markerMgr.PS_NotifyResumeMarkersChanged_S();

		PlayerManager playerManager = GetGame().GetPlayerManager();
		if (playerManager)
		{
			array<int> connected = {};
			playerManager.GetPlayers(connected);
			foreach (int pid : connected)
			{
				pm.ClaimResumedSlot_S(pid);
			}
		}

		int slotCount = m_ResumeRecord.slots.Count();
		int squadCount = m_ResumeRecord.squads.Count();
		m_bResumeFinalising = false;
		m_bStartupBatchDispatched = true;
		AllowSavesIfReady_S();

		Print(string.Format("[PS_Lobby] Resume: hold engaged, %1 slots, %2 squads", slotCount, squadCount), LogLevel.NORMAL);
	}

	protected void OnBeforeSnapshot_S(ESaveGameType saveType)
	{
		m_iSnapshotStartTick = System.GetTickCount();
	}

	protected void OnAfterSnapshot_S(ESaveGameType saveType, bool success)
	{
		string result = "ok";
		if (!success)
			result = "failed";

		Print(string.Format("[PS_Lobby] Snapshot %1 %2 in %3 ms",
			typename.EnumToString(ESaveGameType, saveType), result,
			System.GetTickCount() - m_iSnapshotStartTick), LogLevel.NORMAL);

		if (saveType == ESaveGameType.SHUTDOWN && success)
		{
			m_bStopSaveDone = true;
			SaveGameManager saveManager = GetGame().GetSaveGameManager();
			if (saveManager)
				saveManager.SetSavingAllowed(false);
		}
	}

	void OnNativeLoadResult_S(bool success)
	{
		if (success)
			return;

		if (!m_bSessionSaves)
		{
			Print("[PS_Lobby] Resume: the game reported a failed load (session saves are off)", LogLevel.WARNING);
			return;
		}

		RefuseResume_S("load failed");
	}

	//! @brief Idempotent abort on invalid/partial snapshot: disables saving so close cannot overwrite saves.
	void RefuseResume_S(string cause)
	{
		if (m_bResumeRefused)
			return;
		m_bResumeRefused = true;
		m_bResumePending = false;
		m_bResumeFinalising = false;

		if (GetGame() && GetGame().GetCallqueue())
			GetGame().GetCallqueue().Remove(ResumeCheck_S);

		SaveGameManager saveManager = GetGame().GetSaveGameManager();
		if (saveManager)
		{
			saveManager.SetSavingAllowed(false);
			saveManager.SetEnabledSaveTypes(0);
		}

		Print(string.Format("[PS_Lobby] Resume refused: %1", cause), LogLevel.ERROR);

		SCR_ChatPanelManager chatPanelManager = SCR_ChatPanelManager.GetInstance();
		if (chatPanelManager)
		{
			ChatCommandInvoker invoker = chatPanelManager.GetCommandInvoker("smsg");
			if (invoker)
				invoker.Invoke(null, "#PS-Resume_Refused");
		}

		GetGame().RequestClose();
	}

	//! @brief Opens saving only in GAME after startup body dispatch and with zero body replacements in flight.
	void AllowSavesIfReady_S()
	{
		if (!m_bSessionSaves || !Replication.IsServer())
			return;
		if (GetState() != SCR_EGameModeState.GAME || !m_bStartupBatchDispatched)
			return;
		if (m_iPendingReplacements > 0)
			return;

		if (!m_bRosterCheckedForSaves)
		{
			m_bRosterCheckedForSaves = true;
			CheckRosterForSaves_S();
		}

		SaveGameManager saveManager = GetGame().GetSaveGameManager();
		if (saveManager)
			saveManager.SetSavingAllowed(true);
	}

	void DisallowSaves_S()
	{
		if (!m_bSessionSaves || !Replication.IsServer())
			return;

		SaveGameManager saveManager = GetGame().GetSaveGameManager();
		if (saveManager)
			saveManager.SetSavingAllowed(false);
	}

	protected void CloseSavePhase_S()
	{
		m_bStartupBatchDispatched = false;
		m_bRosterCheckedForSaves = false;
		DisallowSaves_S();
	}

	protected void DiscardSnapshots_S()
	{
		if (!m_bSessionSaves || !Replication.IsServer())
			return;

		SaveGameManager saveManager = GetGame().GetSaveGameManager();
		if (!saveManager)
			return;
		saveManager.SetSavingAllowed(false);

		PS_SaveWaiter waiter = new PS_SaveWaiter();
		waiter.GetOnReady().Insert(OnDiscardReady_S);
		waiter.Start();
	}

	protected void OnDiscardReady_S(Managed context)
	{
		PersistenceSystem persistence = PersistenceSystem.GetInstance();
		if (persistence)
			persistence.ClearStorage(PersistenceSessionStorage);

		SaveGameManager saveManager = GetGame().GetSaveGameManager();
		if (saveManager)
			saveManager.Purge(SaveGameManager.GetCurrentMissionResource(), saveManager.GetCurrentPlaythroughNumber());

		Print("[PS_Lobby] Session saves: snapshots discarded at debriefing", LogLevel.NORMAL);
	}

	void RequestSnapshot_S(int playerId)
	{
		if (!Replication.IsServer())
			return;

		if (!m_bSessionSaves)
		{
			Print(string.Format("[PS_Lobby] Snapshot requested by admin %1 ignored: session saves are off", playerId), LogLevel.WARNING);
			return;
		}

		Print(string.Format("[PS_Lobby] Snapshot requested by admin %1", playerId), LogLevel.NORMAL);
		SaveGameManager saveManager = GetGame().GetSaveGameManager();
		if (saveManager)
			saveManager.RequestSavePoint(ESaveGameType.SCRIPTED);
	}

	protected void CheckRosterForSaves_S()
	{
		PS_PlayableManager playableManager = PS_PlayableManager.GetInstance();
		PersistenceSystem persistence = PersistenceSystem.GetInstance();
		if (!playableManager || !persistence)
			return;

		map<string, int> namesSeen = new map<string, int>();
		set<int> groupsChecked = new set<int>();
		map<RplId, ref PS_PlayableContainer> playables = playableManager.GetPlayables();
		if (!playables)
			return;

		foreach (RplId playableId, PS_PlayableContainer playable : playables)
		{
			if (!playable)
				continue;

			SCR_AIGroup playerGroup = playableManager.GetPlayerGroupByPlayable(playableId);
			if (playerGroup)
			{
				int groupId = playerGroup.GetGroupID();
				if (!groupsChecked.Contains(groupId))
				{
					groupsChecked.Insert(groupId);
					SCR_AIGroup playableGroup = playerGroup.m_BotsGroup;
					if (playableGroup)
					{
						string groupName = playableGroup.GetName();
						if (groupName == "")
						{
							if (playableGroup.IsLoaded())
								Print(string.Format("[PS_Lobby] Session saves: squad groupId=%1 has no entity name; its members cannot be re-attached on a resume", groupId), LogLevel.WARNING);
						}
						else if (namesSeen.Contains(groupName))
							Print(string.Format("[PS_Lobby] Session saves: squads %1 and %2 share entity name '%3'", namesSeen.Get(groupName), groupId, groupName), LogLevel.WARNING);
						else
							namesSeen.Set(groupName, groupId);
					}
				}
			}

			PS_PlayableComponent playableComp = playable.GetPlayableComponent();
			if (playableComp)
			{
				IEntity body = playableComp.GetOwner();
				if (body && persistence.GetId(body).IsNull())
					Print(string.Format("[PS_Lobby] Session saves: slot '%1' body is not tracked by the persistence system; a snapshot with it refuses to resume", playable.GetName()), LogLevel.WARNING);
			}
		}
	}
}

class PS_RespawnWaitContext : Managed
{
	int m_iPlayerId;
	ref PS_RespawnData m_RespawnData;

	void PS_RespawnWaitContext(int playerId, PS_RespawnData respawnData)
	{
		m_iPlayerId = playerId;
		m_RespawnData = respawnData;
	}
}

void PS_SaveWaiterCallback(Managed context);
typedef func PS_SaveWaiterCallback;
typedef ScriptInvokerBase<PS_SaveWaiterCallback> PS_SaveWaiterInvoker;

//! @brief One-shot waiter for an idle SaveGameManager with no body replacement in flight.
class PS_SaveWaiter
{
	protected static ref array<ref PS_SaveWaiter> s_aWaiters = {};

	protected ref PS_SaveWaiterInvoker m_OnReady = new PS_SaveWaiterInvoker();
	protected ref Managed m_Context;
	protected bool m_bDone;

	void PS_SaveWaiter(Managed context = null)
	{
		m_Context = context;
	}

	PS_SaveWaiterInvoker GetOnReady()
	{
		return m_OnReady;
	}

	void Start()
	{
		s_aWaiters.Insert(this);
		SaveGameManager saveManager = GetGame().GetSaveGameManager();
		if (saveManager)
			EventProvider.ConnectEvent(saveManager.OnBusyStateChanged, OnManagerBusyChanged);
		Evaluate();
	}

	static bool IsIdle()
	{
		SaveGameManager saveManager = GetGame().GetSaveGameManager();
		if (saveManager && saveManager.IsBusy())
			return false;

		PS_GameModeCoop gameMode = PS_GameModeCoop.GetInstance();
		if (!gameMode)
			return true;

		return gameMode.GetPendingReplacements() == 0;
	}

	static void ReevaluateAll()
	{
		array<ref PS_SaveWaiter> pending = {};
		foreach (PS_SaveWaiter waiter : s_aWaiters)
			pending.Insert(waiter);

		foreach (PS_SaveWaiter waiter : pending)
			waiter.Evaluate();
	}

	static void CancelAll()
	{
		SaveGameManager saveManager = null;
		if (GetGame())
			saveManager = GetGame().GetSaveGameManager();

		foreach (PS_SaveWaiter waiter : s_aWaiters)
		{
			if (!waiter)
				continue;
			waiter.m_bDone = true;
			if (saveManager)
				EventProvider.DisconnectEvent(saveManager.OnBusyStateChanged, waiter.OnManagerBusyChanged);
		}
		s_aWaiters.Clear();
	}

	[ReceiverAttribute()]
	protected void OnManagerBusyChanged(bool busy)
	{
		if (!busy)
			Evaluate();
	}

	protected void Evaluate()
	{
		if (m_bDone || !IsIdle())
			return;
		m_bDone = true;

		ref PS_SaveWaiter keepAlive = this;
		SaveGameManager saveManager = GetGame().GetSaveGameManager();
		if (saveManager)
			EventProvider.DisconnectEvent(saveManager.OnBusyStateChanged, OnManagerBusyChanged);
		s_aWaiters.RemoveItem(this);

		m_OnReady.Invoke(m_Context);
	}
}

[BaseContainerProps()]
class PS_FactionRespawnCount
{
	[Attribute()]
	FactionKey m_sFactionKey;
	[Attribute()]
	int m_iCount;
	[Attribute()]
	int m_iTime;
	[Attribute()]
	bool m_bWaveMode;
}
