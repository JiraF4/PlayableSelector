[ComponentEditorProps(category: "GameScripted/Character", description: "Set character playable", color: "0 0 255 255", icon: HYBRID_COMPONENT_ICON)]
class PS_PlayableControllerComponentClass : ScriptComponentClass
{
}

// We can send rpc only from authority
// And here we are, modifying player controller since it's only what we have on client.
class PS_PlayableControllerComponent : ScriptComponent
{
	protected IEntity m_Camera;
	protected SCR_EGameModeState m_eMenuState = SCR_EGameModeState.PREGAME;
	protected bool m_bAfterInitialSwitch = false;
	protected vector m_vObserverPosition = "0 0 0";
	protected vector lastCameraTransform[4];
	protected PS_GameModeCoop m_GameModeCoop; // lazy-cached world singleton (stable for this component's life)

	// Diagnostic: one-shot flags to avoid spamming [PS_SpecDiag] logs on the 500ms watchdog tick.
	protected bool m_bSpecDiagSuppressLogged;		// suppress widget detail logged once, cleared on teardown
	protected string m_sSpecDiagLastWatchdogSkip;	// last watchdog skip reason, only log on change
	protected bool m_bPSRestrictedSnapshotRequested_S;

	// Defense Rotation: owner-only cache of whether the local player is locked out, filled by RPC_SetDefenseRotationOwner.
	protected bool m_bPSRotationLocked;

	// Cache the world singleton per connection; retry if component init precedes game-mode creation.
	PS_GameModeCoop GetGameModeCoop()
	{
		if (!m_GameModeCoop)
			m_GameModeCoop = PS_GameModeCoop.Cast(GetGame().GetGameMode());
		return m_GameModeCoop;
	}

	bool m_bOutFreezeTime;

	bool IsOutFreezeTime()
	{
		return m_bOutFreezeTime;
	}

	void SetOutFreezeTime(bool outFreezeTime)
	{
		if (!Replication.IsServer() || m_bOutFreezeTime == outFreezeTime)
			return;

		m_bOutFreezeTime = outFreezeTime;

		PlayerController pc = PlayerController.Cast(GetOwner());
		PS_FreezeManager freezeManager = PS_FreezeManager.GetInstance();
		if (pc && freezeManager)
		{
			IEntity controlled = pc.GetControlledEntity();
			if (controlled)
			{
				Vehicle vehicle = Vehicle.Cast(controlled.GetRootParent());
				if (vehicle)
				{
					if (outFreezeTime)
						freezeManager.PinOutFreezeVehicle_S(vehicle);
					else
						freezeManager.ReleaseOutFreezeVehicle_S(vehicle);
				}
			}
		}

		Rpc(RPC_SetOutFreezeTime, outFreezeTime);
	}

	//! Server to owner; reapply through the game mode so UI and Hard Freeze keep their precedence.
	[RplRpc(RplChannel.Reliable, RplRcver.Owner)]
	void RPC_SetOutFreezeTime(bool outFreezeTime)
	{
		m_bOutFreezeTime = outFreezeTime;
		PS_GameModeCoop gameMode = GetGameModeCoop();
		if (gameMode)
			gameMode.UpdateLocalControls_C();
	}
	
	// Event
	protected ref ScriptInvokerBase<SCR_BaseGameMode_OnPlayerRoleChanged> m_eOnPlayerRoleChange = new ScriptInvokerBase<SCR_BaseGameMode_OnPlayerRoleChanged>();
	ScriptInvokerBase<SCR_BaseGameMode_OnPlayerRoleChanged> GetOnPlayerRoleChange()
	{
		return m_eOnPlayerRoleChange;
	}

	// ------ FactionReady ------
	void SetFactionReady(FactionKey factionKey, int readyValue)
	{
		Rpc(RPC_SetFactionReady, factionKey, readyValue);
	}
	[RplRpc(RplChannel.Reliable, RplRcver.Server)]
	void RPC_SetFactionReady(FactionKey factionKey, int readyValue)
	{
		PlayerController playerController = PlayerController.Cast(GetOwner());
		PlayerManager playerManager = GetGame().GetPlayerManager();
		PS_PlayableManager playableManager = PS_PlayableManager.GetInstance();
		if (!Replication.IsServer() || !playerController || !playerManager || !playableManager)
			return;

		// The owned controller supplies identity; the requested faction and value are untrusted.
		int callerPlayerId = playerController.GetPlayerId();
		if (callerPlayerId <= 0 || !playerManager.IsPlayerConnected(callerPlayerId))
			return;
		if (readyValue != 0 && readyValue != 1)
			return;
		if (factionKey == "" || playableManager.GetPlayerFactionKey(callerPlayerId) != factionKey)
			return;
		if (!playableManager.IsPlayerFactionCommander(callerPlayerId))
			return;

		PS_GameModeCoop gameMode = PS_GameModeCoop.Cast(GetGame().GetGameMode());
		if (!gameMode || gameMode.GetState() != SCR_EGameModeState.BRIEFING)
			return;

		playableManager.SetFactionReady(factionKey, readyValue);
	}

	// ------ MenuState ------
	void SetMenuState(SCR_EGameModeState state)
	{
		m_eMenuState = state;
	}

	SCR_EGameModeState GetMenuState()
	{
		return m_eMenuState;
	}

	void SwitchToMenuServer(SCR_EGameModeState state)
	{
		Rpc(RPC_SwitchToMenuServer, state);
	}
	[RplRpc(RplChannel.Reliable, RplRcver.Owner)]
	void RPC_SwitchToMenuServer(SCR_EGameModeState state)
	{
		SwitchToMenu(state);
	}

	void SwitchToMenu(SCR_EGameModeState state)
	{
		SetMenuState(state);
		MenuBase topMenu = GetGame().GetMenuManager().GetTopMenu();
		if (topMenu)
			topMenu.Close();
		GetGame().GetMenuManager().CloseMenuByPreset(ChimeraMenuPreset.PreviewMapMenu);
		GetGame().GetMenuManager().CloseMenuByPreset(ChimeraMenuPreset.CoopLobby);
		GetGame().GetMenuManager().CloseMenuByPreset(ChimeraMenuPreset.CutsceneMenu);
		GetGame().GetMenuManager().CloseMenuByPreset(ChimeraMenuPreset.BriefingMapMenu);
		GetGame().GetMenuManager().CloseMenuByPreset(ChimeraMenuPreset.FadeToGame);
		GetGame().GetMenuManager().CloseMenuByPreset(ChimeraMenuPreset.DebriefingMenu);
		GetGame().GetMenuManager().CloseMenuByPreset(ChimeraMenuPreset.PlayableRespawnMenu);

		// Body-less: tear down the spectator camera/menu on any state change (the GAME case re-opens it
		// below via ApplyPlayable when the player has no slot). No-op when not spectating.
		SwitchFromObserver();

		switch (state)
		{
			case SCR_EGameModeState.PREGAME:
				GetGame().GetMenuManager().OpenMenu(ChimeraMenuPreset.PreviewMapMenu);
				break;
			case SCR_EGameModeState.SLOTSELECTION:
				GetGame().GetMenuManager().OpenMenu(ChimeraMenuPreset.CoopLobby);
				break;
			case SCR_EGameModeState.CUTSCENE:
				GetGame().GetMenuManager().OpenMenu(ChimeraMenuPreset.CutsceneMenu);
				break;
			case SCR_EGameModeState.BRIEFING:
				GetGame().GetMenuManager().OpenMenu(ChimeraMenuPreset.BriefingMapMenu);
				break;
			case SCR_EGameModeState.GAME:
				GetGame().GetCallqueue().Call(ApplyPlayable);
				GetGame().GetMenuManager().OpenMenu(ChimeraMenuPreset.FadeToGame);
				break;
			case SCR_EGameModeState.DEBRIEFING:
				GetGame().GetMenuManager().OpenMenu(ChimeraMenuPreset.DebriefingMenu);
				break;
			case SCR_EGameModeState.POSTGAME:
				GetGame().GetMenuManager().OpenMenu(ChimeraMenuPreset.DebriefingMenu);
				break;
		}

		// Body-less voice: re-evaluate the menu talking device on every menu/state change.
		PS_MenuVoN.Refresh();
	}

	void AdvanceGameState(SCR_EGameModeState state)
	{
		Rpc(RPC_AdvanceGameState, state);
	}
	[RplRpc(RplChannel.Reliable, RplRcver.Server)]
	void RPC_AdvanceGameState(SCR_EGameModeState state)
	{
		PlayerController playerController = PlayerController.Cast(GetOwner());
		PlayerManager playerManager = GetGame().GetPlayerManager();
		if (!playerController || !playerManager)
			return;

		int callerPlayerId = playerController.GetPlayerId();
		if (callerPlayerId <= 0)
			return;

		if (!IsAdminCaller())
		{
			PrintFormat("[PS_AntiCheat] ADMIN_ATTEMPT: %1 action=AdvanceGameState",
				PS_GameModeCoop.PS_AntiCheatPlayerIdentity(callerPlayerId));
			return;
		}

		PS_GameModeCoop gameMode = PS_GameModeCoop.Cast(GetGame().GetGameMode());
		if (!gameMode)
			return;

		gameMode.AdvanceGameState_S(callerPlayerId, state);
	}

	void LoadMission(string missionName)
	{
		Rpc(RPC_LoadMission, missionName);
	}
	[RplRpc(RplChannel.Reliable, RplRcver.Server)]
	void RPC_LoadMission(string missionName)
	{
		// SCR_SaveManagerCore saveManager = GetGame().GetSaveManager();
		// It's litteraly broken on dedicated.
		// saveManager.RestartAndLoad(missionName);
	}

	// ------ FactionLock ------
	void FactionLockSwitch()
	{
		Rpc(RPC_FactionLockSwitch);
	}
	/**
	 * @issue BUG-129
	 * @cause playerRole == EPlayerRole.NONE allowed non-admin GAME_MASTER players to pass.
	 * @solution Gate with IsAdminCaller() (SCR_Global.IsAdmin).
	 */
	[RplRpc(RplChannel.Reliable, RplRcver.Server)]
	void RPC_FactionLockSwitch()
	{
		// only admins can change faction lock
		PlayerController thisPlayerController = PlayerController.Cast(GetOwner());
		if (!thisPlayerController)
			return;
		if (!IsAdminCaller())
		{
			PrintFormat("[PS_AntiCheat] ADMIN_ATTEMPT: %1 action=FactionLockSwitch",
				PS_GameModeCoop.PS_AntiCheatPlayerIdentity(thisPlayerController.GetPlayerId()));
			return;
		}

		PS_GameModeCoop gameMode = PS_GameModeCoop.Cast(GetGame().GetGameMode());
		if (gameMode)
			gameMode.FactionLockSwitch();
	}

	// ------ FreezeTimer & HardFreeze ------
	protected bool IsAdminCaller()
	{
		PlayerController pc = PlayerController.Cast(GetOwner());
		if (!pc)
			return false;
		int playerId = pc.GetPlayerId();
		if (playerId <= 0)
			return false;
		return SCR_Global.IsAdmin(playerId);
	}

	void HardFreeze(int seconds)
	{
		Rpc(RpcAsk_HardFreeze, seconds);
	}

	[RplRpc(RplChannel.Reliable, RplRcver.Server)]
	void RpcAsk_HardFreeze(int seconds)
	{
		if (!IsAdminCaller())
			return;

		PS_GameModeCoop gameMode = PS_GameModeCoop.Cast(GetGame().GetGameMode());
		if (!gameMode || gameMode.GetState() != SCR_EGameModeState.GAME)
			return;

		seconds = Math.Clamp(seconds, -86400, 86400);

		PS_FreezeManager freezeManager = PS_FreezeManager.GetInstance();
		if (!freezeManager)
			return;

		if (seconds < 0 && !freezeManager.IsHardFreezeActive())
			return;

		freezeManager.StartHardFreeze_S(seconds);
	}

	void Snapshot()
	{
		Rpc(RpcAsk_Snapshot);
	}

	[RplRpc(RplChannel.Reliable, RplRcver.Server)]
	void RpcAsk_Snapshot()
	{
		if (!IsAdminCaller())
			return;

		PS_GameModeCoop gameMode = PS_GameModeCoop.GetInstance();
		if (!gameMode || gameMode.GetState() != SCR_EGameModeState.GAME)
			return;

		PlayerController pc = PlayerController.Cast(GetOwner());
		if (!pc)
			return;

		gameMode.RequestSnapshot_S(pc.GetPlayerId());
	}

	// ------ StageTimer ------
	void StageTimerPause()
	{
		Rpc(RpcAsk_StageTimerPause);
	}

	[RplRpc(RplChannel.Reliable, RplRcver.Server)]
	void RpcAsk_StageTimerPause()
	{
		if (!IsAdminCaller())
		{
			PlayerController pc = PlayerController.Cast(GetOwner());
			if (pc)
				PrintFormat("[PS_AntiCheat] ADMIN_ATTEMPT: %1 action=StageTimerPause", PS_GameModeCoop.PS_AntiCheatPlayerIdentity(pc.GetPlayerId()));
			return;
		}

		PS_StageTimerManager stageTimer = PS_StageTimerManager.GetInstance();
		if (stageTimer)
			stageTimer.Pause_S();
	}

	void StageTimerStart()
	{
		Rpc(RpcAsk_StageTimerStart);
	}

	[RplRpc(RplChannel.Reliable, RplRcver.Server)]
	void RpcAsk_StageTimerStart()
	{
		if (!IsAdminCaller())
		{
			PlayerController pc = PlayerController.Cast(GetOwner());
			if (pc)
				PrintFormat("[PS_AntiCheat] ADMIN_ATTEMPT: %1 action=StageTimerStart", PS_GameModeCoop.PS_AntiCheatPlayerIdentity(pc.GetPlayerId()));
			return;
		}

		PS_StageTimerManager stageTimer = PS_StageTimerManager.GetInstance();
		if (stageTimer)
			stageTimer.Start_S();
	}

	void ClearDefenseRotation()
	{
		Rpc(RpcAsk_ClearDefenseRotation);
	}

	[RplRpc(RplChannel.Reliable, RplRcver.Server)]
	void RpcAsk_ClearDefenseRotation()
	{
		if (!IsAdminCaller())
		{
			PlayerController pc = PlayerController.Cast(GetOwner());
			if (pc)
				PrintFormat("[PS_AntiCheat] ADMIN_ATTEMPT: %1 action=ClearDefenseRotation", PS_GameModeCoop.PS_AntiCheatPlayerIdentity(pc.GetPlayerId()));
			return;
		}

		PS_DefenseRotationManager manager = PS_DefenseRotationManager.GetInstance();
		if (manager)
			manager.Clear_S();
	}

	void SetManualDefenseFaction_C(FactionKey factionKey, bool isDefense)
	{
		Rpc(RpcAsk_SetManualDefenseFaction, factionKey, isDefense);
	}

	//! Owner -> Server; admin-only toggle for manual defense faction override.
	[RplRpc(RplChannel.Reliable, RplRcver.Server)]
	protected void RpcAsk_SetManualDefenseFaction(FactionKey factionKey, bool isDefense)
	{
		if (!Replication.IsServer())
			return;

		if (!IsAdminCaller())
		{
			PlayerController pc = PlayerController.Cast(GetOwner());
			if (pc)
				PrintFormat("[PS_AntiCheat] ADMIN_ATTEMPT: %1 action=SetManualDefenseFaction faction=%2", PS_GameModeCoop.PS_AntiCheatPlayerIdentity(pc.GetPlayerId()), factionKey);
			return;
		}

		PS_DefenseRotationManager manager = PS_DefenseRotationManager.GetInstance();
		if (manager)
			manager.SetManualDefenseFaction_S(factionKey, isDefense);
	}

	void ClearManualDefenseFactions_C()
	{
		Rpc(RpcAsk_ClearManualDefenseFactions);
	}

	//! Owner -> Server; admin-only reset of manual defense faction overrides.
	[RplRpc(RplChannel.Reliable, RplRcver.Server)]
	protected void RpcAsk_ClearManualDefenseFactions()
	{
		if (!Replication.IsServer())
			return;

		if (!IsAdminCaller())
		{
			PlayerController pc = PlayerController.Cast(GetOwner());
			if (pc)
				PrintFormat("[PS_AntiCheat] ADMIN_ATTEMPT: %1 action=ClearManualDefenseFactions", PS_GameModeCoop.PS_AntiCheatPlayerIdentity(pc.GetPlayerId()));
			return;
		}

		PS_DefenseRotationManager manager = PS_DefenseRotationManager.GetInstance();
		if (manager)
			manager.ClearManualDefenseFactions_S();
	}

	void StageTimerSet(int seconds, bool isRelative)
	{
		Rpc(RpcAsk_StageTimerSet, seconds, isRelative);
	}

	[RplRpc(RplChannel.Reliable, RplRcver.Server)]
	void RpcAsk_StageTimerSet(int seconds, bool isRelative)
	{
		if (!IsAdminCaller())
		{
			PlayerController pc = PlayerController.Cast(GetOwner());
			if (pc)
				PrintFormat("[PS_AntiCheat] ADMIN_ATTEMPT: %1 action=StageTimerSet", PS_GameModeCoop.PS_AntiCheatPlayerIdentity(pc.GetPlayerId()));
			return;
		}

		seconds = Math.Clamp(seconds, -86400, 86400);

		PS_StageTimerManager stageTimer = PS_StageTimerManager.GetInstance();
		if (stageTimer)
			stageTimer.AdjustTimer_S(seconds, isRelative);
	}

	void FreezeTimerAdvance(int time)
	{
		Rpc(RPC_FreezeTimerAdvance, time);
	}

	[RplRpc(RplChannel.Reliable, RplRcver.Server)]
	void RPC_FreezeTimerAdvance(int time)
	{
		if (!IsAdminCaller())
			return;

		PS_GameModeCoop gameMode = PS_GameModeCoop.Cast(GetGame().GetGameMode());
		if (!gameMode || gameMode.GetState() != SCR_EGameModeState.GAME || gameMode.IsFreezeTimeEnd())
			return;

		time = Math.Clamp(time, -86400, 86400);
		if (time == 0)
			return;

		gameMode.FreezeTimerAdvance(time);
	}

	void FreezeTimerEnd()
	{
		Rpc(RPC_FreezeTimerEnd);
	}

	[RplRpc(RplChannel.Reliable, RplRcver.Server)]
	void RPC_FreezeTimerEnd()
	{
		PlayerController playerController = PlayerController.Cast(GetOwner());
		PlayerManager playerManager = GetGame().GetPlayerManager();
		if (!playerController || !playerManager)
			return;

		int callerPlayerId = playerController.GetPlayerId();
		if (callerPlayerId <= 0)
			return;

		if (!IsAdminCaller())
		{
			PrintFormat("[PS_AntiCheat] ADMIN_ATTEMPT: %1 action=FreezeTimerEnd",
				PS_GameModeCoop.PS_AntiCheatPlayerIdentity(callerPlayerId));
			return;
		}

		PS_GameModeCoop gameMode = PS_GameModeCoop.Cast(GetGame().GetGameMode());
		if (!gameMode)
			return;

		gameMode.TryAdminFreezeEnd_S(callerPlayerId);
	}
	
	// ------ SpawnPrefab ------
	void SpawnPrefab(string GUID, vector position)
	{
		IEntity camera = GetGame().GetCameraManager().CurrentCamera();
		if (position == "0 0 0")
			position = camera.GetOrigin();
		Rpc(RPC_SpawnPrefab, position, GUID);
	}
	[RplRpc(RplChannel.Reliable, RplRcver.Server)]
	void RPC_SpawnPrefab(vector position, string GUID)
	{
		PlayerController thisPlayerController = PlayerController.Cast(GetOwner());
		if (!SCR_Global.IsAdmin(thisPlayerController.GetPlayerId()))
		{
			PrintFormat("[PS_AntiCheat] ADMIN_ATTEMPT: %1 action=SpawnPrefab guid='%2' pos=(%3,%4,%5)",
				PS_GameModeCoop.PS_AntiCheatPlayerIdentity(thisPlayerController.GetPlayerId()),
				GUID, position[0], position[1], position[2]);
			return;
		}

		Resource resource = Resource.Load(GUID);
		EntitySpawnParams entitySpawnParams = new EntitySpawnParams();
		Math3D.MatrixIdentity4(entitySpawnParams.Transform);
		entitySpawnParams.Transform[3] = position;

		IEntity entity = GetGame().SpawnEntityPrefab(resource, GetGame().GetWorld(), entitySpawnParams);
		if (!entity)
			return;
		Physics physics = entity.GetPhysics();
		if (physics)
			physics.SetActive(ActiveState.ACTIVE);
	}
	
	// ------ SpawnAdministrator ------
	void SpawnAdministrator(vector position)
	{
		Rpc(RPC_SpawnAdministrator, position);
	}
	[RplRpc(RplChannel.Reliable, RplRcver.Server)]
	void RPC_SpawnAdministrator(vector position)
	{
		PlayerController thisPlayerController = PlayerController.Cast(GetOwner());
		if (!SCR_Global.IsAdmin(thisPlayerController.GetPlayerId()))
		{
			PrintFormat("[PS_AntiCheat] ADMIN_ATTEMPT: %1 action=SpawnAdministrator pos=(%2,%3,%4)",
				PS_GameModeCoop.PS_AntiCheatPlayerIdentity(thisPlayerController.GetPlayerId()),
				position[0], position[1], position[2]);
			return;
		}

		Resource resource = Resource.Load("{3C87CA398115BBD4}Prefabs/Characters/Core/Character_Administrator.et");
		EntitySpawnParams entitySpawnParams = new EntitySpawnParams();
		Math3D.MatrixIdentity4(entitySpawnParams.Transform);
		entitySpawnParams.Transform[3] = position;

		IEntity entity = GetGame().SpawnEntityPrefab(resource, GetGame().GetWorld(), entitySpawnParams);
		if (!entity)
			return;
		SCR_ChimeraCharacter character = SCR_ChimeraCharacter.Cast(entity);
		RplComponent rpl = RplComponent.Cast(entity.FindComponent(RplComponent));
		if (rpl)
			rpl.GiveExt(thisPlayerController.GetRplIdentity(), false);
		thisPlayerController.SetControlledEntity(entity);
	}
	
	// ------ RespawnPlayable ------
	void RespawnPlayable(RplId playableId, bool useInitPosition)
	{
		if (Replication.IsServer())
			RPC_RespawnPlayable(playableId, useInitPosition);
		else
			Rpc(RPC_RespawnPlayable, playableId, useInitPosition);
	}
	[RplRpc(RplChannel.Reliable, RplRcver.Server)]
	void RPC_RespawnPlayable(RplId playableId, bool useInitPosition)
	{
		PlayerController thisPlayerController = PlayerController.Cast(GetOwner());
		if (!thisPlayerController || !SCR_Global.IsAdmin(thisPlayerController.GetPlayerId()))
		{
			if (thisPlayerController)
			{
				PrintFormat("[PS_AntiCheat] ADMIN_ATTEMPT: %1 action=RespawnPlayable playableId=%2 useInitPos=%3",
					PS_GameModeCoop.PS_AntiCheatPlayerIdentity(thisPlayerController.GetPlayerId()),
					playableId, useInitPosition);
			}
			return;
		}

		PS_GameModeCoop gameMode = PS_GameModeCoop.GetInstance();
		SaveGameManager saveManager = GetGame().GetSaveGameManager();
		if (gameMode && gameMode.IsSessionSavesEnabled() && saveManager && saveManager.IsBusy())
		{
			PS_SaveWaiter waiter = new PS_SaveWaiter(new PS_AdminRespawnWaitContext(playableId, useInitPosition, true));
			waiter.GetOnReady().Insert(OnAdminRespawnSaveIdle_S);
			waiter.Start();
			return;
		}

		ExecuteRespawnPlayable_S(playableId, useInitPosition);
	}

	protected void OnAdminRespawnSaveIdle_S(Managed context)
	{
		PS_AdminRespawnWaitContext waitCtx = PS_AdminRespawnWaitContext.Cast(context);
		if (!waitCtx)
			return;

		if (waitCtx.m_bIsPlayableId)
			ExecuteRespawnPlayable_S(waitCtx.m_TargetRplId, waitCtx.m_bInitPosition);
		else
			ExecuteForceRespawnPlayer_S(waitCtx.m_TargetRplId, waitCtx.m_bInitPosition);
	}

	protected void ExecuteRespawnPlayable_S(RplId playableId, bool useInitPosition)
	{
		RplComponent rplComponent = RplComponent.Cast(Replication.FindItem(playableId));
		if (!rplComponent)
			return;
		
		SCR_ChimeraCharacter character = SCR_ChimeraCharacter.Cast(rplComponent.GetEntity());
		if (!character)
			return;

		EntityPrefabData prefab = character.GetPrefabData();
		if (!prefab)
			return;
		
		PS_PlayableComponent oldPlayableComponent = character.PS_GetPlayable();
		PS_PlayableManager playableManager = PS_PlayableManager.GetInstance();
		if (!oldPlayableComponent || !playableManager)
			return;

		SCR_AIGroup aiGroup = playableManager.GetPlayerGroupByPlayable(oldPlayableComponent.GetRplId());
		if (!aiGroup || !aiGroup.m_BotsGroup)
			return;

		EntitySpawnParams params = new EntitySpawnParams();
		if (useInitPosition)
			oldPlayableComponent.GetSpawnTransform(params.Transform);
		else
			character.GetWorldTransform(params.Transform);

		PS_GameModeCoop gameMode = PS_GameModeCoop.GetInstance();
		if (gameMode)
			gameMode.AcquireReplacement_S();
		
		SCR_ChimeraCharacter newCharacter = SCR_ChimeraCharacter.Cast(GetGame().SpawnEntityPrefab(Resource.Load(prefab.GetPrefabName()), GetGame().GetWorld(), params));
		if (!newCharacter)
		{
			if (gameMode)
				gameMode.ReleaseReplacement_S();
			return;
		}
		PS_PlayableComponent playableContainer = newCharacter.PS_GetPlayable();
		if (!playableContainer)
		{
			if (gameMode)
				gameMode.ReleaseReplacement_S();
			return;
		}

		SCR_AIGroup playabelGroup = aiGroup.m_BotsGroup;
		playabelGroup.AddAIEntityToGroup(newCharacter);
		playableManager.SetPlayablePlayerGroupId(playableContainer.GetRplId(), aiGroup.GetGroupID());

		playableContainer.SetPlayable(true);
		oldPlayableComponent.SetPlayable(false);

		character.GetDamageManager().Kill(Instigator.CreateInstigator(newCharacter));
		character.GetDamageManager().SetHealthScaled(0);
		GetGame().GetCallqueue().CallLater(RPC_ForceRespawnPlayerLate, 300, false, character, oldPlayableComponent.GetRplId(), newCharacter, playableContainer);
	}

	// ------ ForceRespawnPlayer ------
	void ForceRespawnPlayer(bool initPosition = false)
	{
		IEntity camera = GetGame().GetCameraManager().CurrentCamera();
		if (!camera)
			return;
		// the streamed target is whoever the watcher is looking through
		SCR_ChimeraCharacter character = PS_FirstPersonSpectatorView.GetInstance().GetTargetCharacter();
		if (!character)
		{
			SCR_AttachEntity attachEntity = SCR_AttachEntity.Cast(camera.GetParent());
			if (!attachEntity)
				return;

			character = SCR_ChimeraCharacter.Cast(attachEntity.GetTarget());
		}
		if (!character)
			return;

		Rpc(RPC_ForceRespawnPlayer, Replication.FindItemId(character), initPosition);
	}
	[RplRpc(RplChannel.Reliable, RplRcver.Server)]
	void RPC_ForceRespawnPlayer(RplId respawnEntityRplId, bool initPosition)
	{
		PlayerController thisPlayerController = PlayerController.Cast(GetOwner());
		if (!thisPlayerController || !SCR_Global.IsAdmin(thisPlayerController.GetPlayerId()))
		{
			if (thisPlayerController)
			{
				PrintFormat("[PS_AntiCheat] ADMIN_ATTEMPT: %1 action=ForceRespawnPlayer entityRplId=%2 initPos=%3",
					PS_GameModeCoop.PS_AntiCheatPlayerIdentity(thisPlayerController.GetPlayerId()),
					respawnEntityRplId, initPosition);
			}
			return;
		}

		PS_GameModeCoop gameMode = PS_GameModeCoop.GetInstance();
		SaveGameManager saveManager = GetGame().GetSaveGameManager();
		if (gameMode && gameMode.IsSessionSavesEnabled() && saveManager && saveManager.IsBusy())
		{
			PS_SaveWaiter waiter = new PS_SaveWaiter(new PS_AdminRespawnWaitContext(respawnEntityRplId, initPosition, false));
			waiter.GetOnReady().Insert(OnAdminRespawnSaveIdle_S);
			waiter.Start();
			return;
		}

		ExecuteForceRespawnPlayer_S(respawnEntityRplId, initPosition);
	}

	protected void ExecuteForceRespawnPlayer_S(RplId respawnEntityRplId, bool initPosition)
	{
		SCR_ChimeraCharacter character = SCR_ChimeraCharacter.Cast(Replication.FindItem(respawnEntityRplId));
		if (!character)
			return;

		EntityPrefabData prefab = character.GetPrefabData();
		if (!prefab)
			return;

		PS_PlayableComponent oldPlayableComponent = character.PS_GetPlayable();
		PS_PlayableManager playableManager = PS_PlayableManager.GetInstance();
		if (!oldPlayableComponent || !playableManager)
			return;

		SCR_AIGroup aiGroup = playableManager.GetPlayerGroupByPlayable(oldPlayableComponent.GetRplId());
		if (!aiGroup || !aiGroup.m_BotsGroup)
			return;

		EntitySpawnParams params = new EntitySpawnParams();
		if (initPosition)
			oldPlayableComponent.GetSpawnTransform(params.Transform);
		else
			character.GetWorldTransform(params.Transform);

		PS_GameModeCoop gameMode = PS_GameModeCoop.GetInstance();
		if (gameMode)
			gameMode.AcquireReplacement_S();

		SCR_ChimeraCharacter newCharacter = SCR_ChimeraCharacter.Cast(GetGame().SpawnEntityPrefab(Resource.Load(prefab.GetPrefabName()), GetGame().GetWorld(), params));
		if (!newCharacter)
		{
			if (gameMode)
				gameMode.ReleaseReplacement_S();
			return;
		}
		PS_PlayableComponent playableContainer = newCharacter.PS_GetPlayable();
		if (!playableContainer)
		{
			if (gameMode)
				gameMode.ReleaseReplacement_S();
			return;
		}

		SCR_AIGroup playabelGroup = aiGroup.m_BotsGroup;
		playabelGroup.AddAIEntityToGroup(newCharacter);
		playableManager.SetPlayablePlayerGroupId(playableContainer.GetRplId(), aiGroup.GetGroupID());

		playableContainer.SetPlayable(true);
		oldPlayableComponent.SetPlayable(false);

		character.GetDamageManager().Kill(Instigator.CreateInstigator(newCharacter));
		character.GetDamageManager().SetHealthScaled(0);
		GetGame().GetCallqueue().CallLater(RPC_ForceRespawnPlayerLate, 300, false, character, oldPlayableComponent.GetRplId(), newCharacter, playableContainer);
	}

	// oldPlayableId is the OLD playable's RplId, captured at schedule time. The old body (and its
	// PS_PlayableComponent, which lives ON that body) can be deleted in the 300ms before this fires, so we
	// must NOT depend on a live oldPlayableComponent reference here - the original did and threw a VME
	// (null 'character') from OnUpdate every frame. The player/group lookups below are RplId-keyed maps in
	// PS_PlayableManager that outlive the entity, so the re-home still completes correctly when the body
	// is already gone; we only skip the parts that genuinely need the (now-deleted) body.
	void RPC_ForceRespawnPlayerLate(SCR_ChimeraCharacter character, RplId oldPlayableId, SCR_ChimeraCharacter newCharacter, PS_PlayableComponent playableContainer)
	{
		// While the old body still exists, keep killing it until the engine reports it fully destroyed.
		// A deleted body (null) is already "destroyed", so fall through to the re-home in that case.
		if (character && character.GetDamageManager())
		{
			character.GetDamageManager().Kill(Instigator.CreateInstigator(newCharacter));
			character.GetDamageManager().SetHealthScaled(0);
			if (!character.GetDamageManager().IsDestroyed())
			{
				GetGame().GetCallqueue().CallLater(RPC_ForceRespawnPlayerLate, 300, false, character, oldPlayableId, newCharacter, playableContainer);
				return;
			}
		}

		PS_GameModeCoop gameMode = PS_GameModeCoop.GetInstance();
		if (!playableContainer)
		{
			if (gameMode)
				gameMode.ReleaseReplacement_S();
			return;
		}

		PS_PlayableManager playableManager = PS_PlayableManager.GetInstance();
		PS_VoNRoomsManager VoNRoomsManager = PS_VoNRoomsManager.GetInstance();
		SCR_AIGroup aiGroup = null;
		if (playableManager)
			aiGroup = playableManager.GetPlayerGroupByPlayable(oldPlayableId);
		if (!aiGroup)
		{
			if (gameMode)
				gameMode.ReleaseReplacement_S();
			return;
		}
		SCR_AIGroup playabelGroup = aiGroup.GetSlave();
		// Only re-home the old body into the bot group if it still exists.
		if (playabelGroup && character)
			playabelGroup.AddAIEntityToGroup(character);
		playableManager.SetPlayablePlayerGroupId(playableContainer.GetRplId(), aiGroup.GetGroupID());
		int playerId = playableManager.GetPlayerByPlayableRemembered(oldPlayableId);
		if (VoNRoomsManager)
			VoNRoomsManager.QueueSlotChannelUpdate_S(playerId);
		if (playerId > -1)
		{
			GetGame().GetCallqueue().CallLater(RPC_ForceRespawnPlayerLate2, 500, false, playerId, playableContainer);
			return;
		}

		if (gameMode)
			gameMode.ReleaseReplacement_S();
	}
	void RPC_ForceRespawnPlayerLate2(int playerId, PS_PlayableComponent playable)
	{
		PS_PlayableManager playableManager = PS_PlayableManager.GetInstance();
		if (playableManager && playable)
		{
			playableManager.SetPlayerPlayable(playerId, playable.GetRplId());
			ForceSwitch(playerId);
		}

		PS_GameModeCoop gameMode = PS_GameModeCoop.GetInstance();
		if (gameMode)
			gameMode.ReleaseReplacement_S();
	}

	// Just don't look at it.
	override protected void OnPostInit(IEntity owner)
	{  
		/*
		EntitySpawnParams params = new EntitySpawnParams(); 
		Resource resource = Resource.Load("{6EAA30EF620F4A2E}Prefabs/Editor/Camera/ManualCameraSpectator.et");
		m_Camera = GetGame().SpawnEntityPrefab(resource, GetGame().GetWorld(), params);
		*/
		
		SCR_PlayerController playerController = SCR_PlayerController.Cast(PlayerController.Cast(GetOwner()));
		playerController.m_OnControlledEntityChanged.Insert(OnControlledEntityChanged);

		PS_GameModeCoop gameModeCoop = PS_GameModeCoop.Cast(GetGame().GetGameMode());
		if (!gameModeCoop)
			return;

		ScriptInvokerBase<SCR_BaseGameMode_OnPlayerRoleChanged> onPlayerRoleChanged = gameModeCoop.GetOnPlayerRoleChange();
		if (!onPlayerRoleChanged)
			return;

		onPlayerRoleChanged.Insert(OnPlayerRoleChange);
	}

	void OnPlayerRoleChange(int playerId, EPlayerRole roleFlags)
	{
		m_eOnPlayerRoleChange.Invoke(playerId, roleFlags);
	}

	// We change to VoN boi lets enable camera
	private void OnControlledEntityChanged(IEntity from, IEntity to)
	{
		PlayerController thisPlayerController = PlayerController.Cast(GetOwner());
		if (Replication.IsServer())
		{
			PS_VoNRoomsManager vonManager = PS_VoNRoomsManager.GetInstance();
			if (vonManager)
				GetGame().GetCallqueue().CallLater(vonManager.UpdateParked_S, 0, false, thisPlayerController.GetPlayerId());
		}

		RplComponent rpl = RplComponent.Cast(GetOwner().FindComponent(RplComponent));
		if (!rpl.IsOwner())
			return;

		// Body-less voice: control changes flip menu-speaker state (took a playable / died) -
		// re-evaluate the local menu talking device.
		PS_MenuVoN.Refresh();

		// Remember where control was lost - the spectator camera starts there.
		if (!to && from)
			m_vObserverPosition = from.GetOrigin();

		// Body-less: the old design keyed the observer transitions off a PS_LobbyVoNComponent on the
		// controlled body. There is no body now (vonTo would ALWAYS be null -> SwitchFromObserver fired on
		// every change, tearing the spectator down). Decide off the new entity's life state instead:
		// returning to a LIVING character means the player is back in the game (leave spectator + tell the
		// editor core we are alive so it releases the camera). Control going to NULL or to a DEAD corpse
		// must NOT tear the spectator down - that path is owned by SendPlayerToSpectator_S /
		// RPC_EnterSpectator, which also DELETES the corpse so control drops to null and frees VONDirect.
		bool toIsLivingCharacter = false;
		ChimeraCharacter toCharacter = ChimeraCharacter.Cast(to);
		if (toCharacter)
		{
			SCR_DamageManagerComponent toDmg = SCR_DamageManagerComponent.Cast(toCharacter.FindComponent(SCR_DamageManagerComponent));
			toIsLivingCharacter = !toDmg || toDmg.GetState() != EDamageState.DESTROYED;
		}

		// Diagnostic: log every control transition (death, respawn, reconnect).
		string fromDesc = "null";
		if (from) fromDesc = from.ClassName();
		string toDesc = "null";
		if (to) toDesc = to.ClassName();
		string toDmgStr = "nullEntity";
		if (toCharacter)
		{
			SCR_DamageManagerComponent toDmg2 = SCR_DamageManagerComponent.Cast(toCharacter.FindComponent(SCR_DamageManagerComponent));
			if (toDmg2) toDmgStr = toDmg2.GetState().ToString();
			else toDmgStr = "noDmg";
		}
		PrintFormat("[PS_SpecDiag] OnControlledEntityChanged: from=%1 to=%2 dmgState=%3 isLiving=%4 isMenuSpeaker=%5",
			fromDesc, toDesc, toDmgStr, toIsLivingCharacter,
			SCR_VoNComponent.PS_IsMenuSpeaker(thisPlayerController.GetPlayerId()));

		if (toIsLivingCharacter)
		{
			SwitchFromObserver();
			PS_GameModeCoop gameModeCoop = PS_GameModeCoop.Cast(GetGame().GetGameMode());
			if (gameModeCoop.GetState() == SCR_EGameModeState.GAME)
				GetGame().GetCallqueue().Call(TellFuckingEditorCoreThanWeAlive, thisPlayerController.GetPlayerId(), to);
		}
	}
	
	// There is sure no ебанорго game modes without spawns, yeah sure блять
	void TellFuckingEditorCoreThanWeAlive(int playerId, IEntity entity)
	{
		PS_GameModeCoop gameModeCoop = PS_GameModeCoop.Cast(GetGame().GetGameMode());
		if (gameModeCoop.IsFreezeTimeEnd() && gameModeCoop.GetDisableBuildingModeAfterFreezeTime())
			 return;
		SCR_BaseGameMode.Cast(GetGame().GetGameMode()).GetOnPlayerSpawned().Invoke(playerId, entity);
		Rpc(AndFuckingServerTo, playerId, Replication.FindItemId(entity))
	}
	[RplRpc(RplChannel.Reliable, RplRcver.Server)]
	void AndFuckingServerTo(int playerId, RplId entityId)
	{
		IEntity entity = IEntity.Cast(Replication.FindItem(entityId));
		SCR_BaseGameMode.Cast(GetGame().GetGameMode()).GetOnPlayerSpawned().Invoke(playerId, entity);
	}
	
	void ChangeFactionKey(int playerId, FactionKey factionKey)
	{
		Rpc(RPC_ChangeFactionKey, playerId, factionKey)
	}
	/**
	 * @issue BUG-120, BUG-129
	 * @cause Unvalidated factionKey could poison balance maps and EPlayerRole.NONE allowed GAME_MASTER bypass.
	 * @solution Allow only self or IsAdminCaller(), keep pin admin-only, and validate non-empty factionKey against FactionManager.
	 */
	[RplRpc(RplChannel.Reliable, RplRcver.Server)]
	void RPC_ChangeFactionKey(int playerId, FactionKey factionKey)
	{
		PS_PlayableManager playableManager = PS_PlayableManager.GetInstance();
		PlayerController thisPlayerController = PlayerController.Cast(GetOwner());
		PS_GameModeCoop gameModeCoop = PS_GameModeCoop.Cast(GetGame().GetGameMode());
		if (!playableManager || !thisPlayerController || !gameModeCoop)
			return;

		int callerId = thisPlayerController.GetPlayerId();
		bool isAdmin = IsAdminCaller();

		if (callerId != playerId && !isAdmin)
			return;
		if (playableManager.GetPlayerPin(playerId) && !isAdmin)
			return;

		if (factionKey != "")
		{
			FactionManager factionManager = GetGame().GetFactionManager();
			if (!factionManager || !factionManager.GetFactionByKey(factionKey))
			{
				PrintFormat("[PS_AntiCheat] INVALID_FACTION: %1 faction='%2'",
					PS_GameModeCoop.PS_AntiCheatPlayerIdentity(callerId), factionKey);
				return;
			}
		}

		// Check faction balance
		if (!isAdmin && !gameModeCoop.CanJoinFaction(factionKey, playableManager.GetPlayerFactionKey(playerId)))
			return;

		// Defense Rotation: separate predicate on purpose, QuickTvT overrides CanJoinFaction without super().
		if (!isAdmin && !gameModeCoop.PS_DefenseRotationAllowsJoin_S(playerId, factionKey))
		{
			PrintFormat("[PS_DefenseRotation] DENY: %1 action=ChangeFactionKey faction=%2",
				PS_GameModeCoop.PS_AntiCheatPlayerIdentity(callerId), factionKey);
			return;
		}

		playableManager.SetPlayerFactionKey(playerId, factionKey);
	}

	// ------------------ VoN controlls ------------------
	void MoveToVoNRoomByKey(int playerId, string channelKey)
	{
		MoveToVoNRoom(playerId, channelKey);
	}

	void MoveToVoNRoom(int playerId, string channelKey)
	{
		Rpc(RPC_MoveVoNToRoom, playerId, channelKey);
	}

	// Caller identity comes from this owned controller; the requested target is untrusted.
	[RplRpc(RplChannel.Reliable, RplRcver.Server)]
	void RPC_MoveVoNToRoom(int playerId, string channelKey)
	{
		PlayerManager playerManager = GetGame().GetPlayerManager();
		PlayerController playerController = PlayerController.Cast(GetOwner());
		PS_VoNRoomsManager vonManager = PS_VoNRoomsManager.GetInstance();
		if (!Replication.IsServer() || !playerManager || !playerController || !vonManager)
			return;

		int callerPlayerId = playerController.GetPlayerId();
		if (callerPlayerId <= 0 || playerId <= 0 || !playerManager.IsPlayerConnected(playerId))
			return;

		bool allowed;
		if (callerPlayerId == playerId)
			allowed = vonManager.CanPlayerJoinChannel(playerId, channelKey);
		else
			allowed = SCR_Global.IsAdmin(callerPlayerId) || vonManager.CanPlayerVoiceKick(callerPlayerId, playerId, channelKey);
		if (!allowed)
		{
			PrintFormat("[PS_VoN] Channel move denied: caller=%1 target=%2 channel='%3'", callerPlayerId, playerId, channelKey);
			return;
		}
		vonManager.SetPlayerChannel_S(playerId, channelKey);
	}

	void GetArmaIdFromServer(int playerId)
	{
		Rpc(RPC_GetArmaIdFromServer_Server, playerId);
	}
	/**
	 * @issue BUG-110
	 * @cause Any client could request and receive any other player's identity GUID.
	 * @solution Allow only self or IsAdminCaller(); log and drop unauthorized requests.
	 */
	[RplRpc(RplChannel.Reliable, RplRcver.Server)]
	void RPC_GetArmaIdFromServer_Server(int playerId)
	{
		PlayerController thisPlayerController = PlayerController.Cast(GetOwner());
		if (!thisPlayerController)
			return;
		int callerId = thisPlayerController.GetPlayerId();
		if (playerId != callerId && !IsAdminCaller())
		{
			PrintFormat("[PS_AntiCheat] ADMIN_ATTEMPT: %1 action=GetArmaIdFromServer target=%2",
				PS_GameModeCoop.PS_AntiCheatPlayerIdentity(callerId), playerId);
			return;
		}
		string playerUUID = GetGame().GetBackendApi().GetPlayerIdentityId(playerId);
		Rpc(RPC_GetArmaIdFromServer_Owner, playerUUID);
	}
	[RplRpc(RplChannel.Reliable, RplRcver.Owner)]
	void RPC_GetArmaIdFromServer_Owner(string playerUUID)
	{
		System.ExportToClipboard(playerUUID);
	}

	void SetDefenseRotationState_S(int playerId, bool locked)
	{
		Rpc(RPC_SetDefenseRotationOwner, playerId, locked);
	}

	// Owner channel only: unlike the prototype, a player never learns anyone else's lock state.
	[RplRpc(RplChannel.Reliable, RplRcver.Owner)]
	void RPC_SetDefenseRotationOwner(int playerId, bool locked)
	{
		PlayerController thisPlayerController = PlayerController.Cast(GetOwner());
		if (!thisPlayerController || thisPlayerController.GetPlayerId() != playerId)
			return;

		m_bPSRotationLocked = locked;
		PrintFormat("[PS_DefenseRotation] OWNER-STATE player=%1 locked=%2", playerId, locked);
	}

	bool IsLocalPlayerDefenseRotationLocked()
	{
		return m_bPSRotationLocked;
	}

	bool IsLocalPlayerDefenseRotationLockedForFaction(FactionKey factionKey)
	{
		if (!m_bPSRotationLocked)
			return false;

		PS_DefenseRotationManager manager = PS_DefenseRotationManager.GetInstance();
		if (manager && manager.HasManualDefenseFactions())
			return manager.IsManualDefenseFaction(factionKey);

		return true;
	}

	protected ref ScriptInvokerString m_eOnPlayerGuidReceived = new ScriptInvokerString();
	ScriptInvokerString GetOnPlayerGuidReceived()
	{
		return m_eOnPlayerGuidReceived;
	}

	void RequestPlayerGuid(int playerId)
	{
		Rpc(RPC_RequestPlayerGuid_Server, playerId);
	}
	/**
	 * @issue BUG-110
	 * @cause Any client could request and receive any other player's identity GUID.
	 * @solution Allow only self or IsAdminCaller(); log and drop unauthorized requests.
	 */
	[RplRpc(RplChannel.Reliable, RplRcver.Server)]
	void RPC_RequestPlayerGuid_Server(int playerId)
	{
		PlayerController thisPlayerController = PlayerController.Cast(GetOwner());
		if (!thisPlayerController)
			return;
		int callerId = thisPlayerController.GetPlayerId();
		if (playerId != callerId && !IsAdminCaller())
		{
			PrintFormat("[PS_AntiCheat] ADMIN_ATTEMPT: %1 action=RequestPlayerGuid target=%2",
				PS_GameModeCoop.PS_AntiCheatPlayerIdentity(callerId), playerId);
			return;
		}
		string playerGuid = GetGame().GetBackendApi().GetPlayerIdentityId(playerId);
		Rpc(RPC_RequestPlayerGuid_Owner, playerGuid);
	}
	[RplRpc(RplChannel.Reliable, RplRcver.Owner)]
	void RPC_RequestPlayerGuid_Owner(string playerGuid)
	{
		m_eOnPlayerGuidReceived.Invoke(playerGuid);
	}

	// ------------------ Observer camera controlls ------------------
	void SaveCameraTransform()
	{
		SCR_CameraEditorComponent cameraManager = SCR_CameraEditorComponent.Cast(SCR_BaseEditorComponent.GetInstance(SCR_CameraEditorComponent, false));
		// The camera editor component isn't always present when the editor closes (EditorClosed path);
		// guard so we don't VME trying to read the last transform off a null manager.
		if (!cameraManager)
			return;
		cameraManager.GetLastCameraTransform(lastCameraTransform);
	}

	// ------------------ Spectator streaming observer: REMOVED ------------------
	// An MPObserver (RplComponent.InsertMPObserver) used to follow the spectator camera and stream the
	// battlefield around the view. It was the ONLY spectator-streaming mechanism among the reference
	// lobbies (Echo and LiteLobby use none) and the main remaining "Replication Flooded/Stalled" lever, so
	// it is removed entirely. Spectators now see only what default NDS streams around their parked corpse,
	// exactly like Echo/LiteLobby. The GetSpectatorStreamingObserver() gamemode flag is now inert.


	void SwitchToObserver(IEntity from)
	{
		SCR_EditorManagerEntity editorManagerEntity = SCR_EditorManagerEntity.GetInstance();
		if (editorManagerEntity.IsOpened())
		{
			PrintFormat("[PS_SpecDiag] SwitchToObserver: BLOCKED - editor is open");
			return;
		}
		
		if (m_Camera)
		{
			PrintFormat("[PS_SpecDiag] SwitchToObserver: BLOCKED - camera already exists");
			return;
		}
		GetGame().GetMenuManager().OpenMenu(ChimeraMenuPreset.SpectatorMenu);
		PlayerController thisPlayerController = PlayerController.Cast(GetOwner());
		IEntity entity = thisPlayerController.GetControlledEntity();
		EntitySpawnParams params = new EntitySpawnParams();
		if (from)
			from.GetTransform(params.Transform);
		// Spectators talk on the global VoN room (matches SendPlayerToSpectator_S and RoomSwitchToGlobal).
		// This was "", "" (the empty-room channel), which briefly routed the spectator to a different
		// channel than everyone else's global room.
		MoveToVoNRoom(thisPlayerController.GetPlayerId(), PS_VoNRoomsManager.GetLobbyChannelKey());
		Resource resource = Resource.Load("{6EAA30EF620F4A2E}Prefabs/Editor/Camera/ManualCameraSpectator.et");
		m_Camera = GetGame().SpawnEntityPrefab(resource, GetGame().GetWorld(), params);

		// Priority: corpse position (death) > saved editor position > last observer position > map center.
		if (from)
		{
			// Death / spectator-with-entity: place camera 5m behind the corpse, looking at it.
			vector corpseTransform[4];
			from.GetTransform(corpseTransform);
			PS_ManualCameraSpectator.Cast(m_Camera).SetCameraBehindPosition(corpseTransform[3], corpseTransform[2]);
		}
		else if (lastCameraTransform[3][1] < 10000 && lastCameraTransform[3][1] > 0)
		{
			m_Camera.SetTransform(lastCameraTransform);
			lastCameraTransform[3][1] = 10000;
		}
		else if (m_vObserverPosition != "0 0 0")
		{
			m_Camera.SetOrigin(m_vObserverPosition);
			m_vObserverPosition = "0 0 0";
		}
		else
		{
			SCR_MapEntity mapEntity = SCR_MapEntity.GetMapInstance();
			vector mapCenter = mapEntity.Size() / 2.0;
			// Use terrain height so the camera doesn't spawn underground on elevated maps.
			BaseWorld world = GetGame().GetWorld();
			float surfaceY = 100;
			if (world)
				surfaceY = world.GetSurfaceY(mapCenter[0], mapCenter[2]) + 100;
			m_Camera.SetOrigin(Vector(mapCenter[0], surfaceY, mapCenter[2]));
		}
		GetGame().GetCameraManager().SetCamera(CameraBase.Cast(m_Camera));

		PS_GameModeCoop gameMode = PS_GameModeCoop.Cast(GetGame().GetGameMode());

		// Diagnostic: log the camera position chosen and game state
		vector camPos = m_Camera.GetOrigin();
		PlayerController ownerPc = PlayerController.Cast(GetOwner());
		int ownerPid = 0;
		if (ownerPc) ownerPid = ownerPc.GetPlayerId();
		string source = "unknown";
		if (from) source = "corpse";
		else if (lastCameraTransform[3][1] >= 10000 || lastCameraTransform[3][1] <= 0) source = "mapCenter";
		else source = "lastEditor";
		string stateStr = "null";
		if (gameMode) stateStr = gameMode.GetState().ToString();
		PrintFormat("[PS_SpecDiag] SwitchToObserver: cameraCreated player=%1 from=%2 pos=(%3,%4,%5) gameState=%6 isMenuSpeaker=%7",
			ownerPid, source, camPos[0], camPos[1], camPos[2],
			stateStr,
			SCR_VoNComponent.PS_IsMenuSpeaker(ownerPid));

		// Suppress third-party screen effects (e.g. LMSuppression blur/vignette) on the spectator
		// camera. The player controls their dead corpse, so these effects persist from the living state.
		SuppressSpectatorScreenEffects();

		// Body-less: keep the spectator camera from being stolen by the corpse death-cam / editor / map.
		StartSpectatorCameraWatchdog();
	}

	void SwitchFromObserver()
	{
		if (!m_Camera)
			return;
		PlayerController pc = PlayerController.Cast(GetOwner());
		int pid = 0;
		if (pc) pid = pc.GetPlayerId();
		PrintFormat("[PS_SpecDiag] SwitchFromObserver: tearing down spectator player=%1 isMenuSpeaker=%2",
			pid, SCR_VoNComponent.PS_IsMenuSpeaker(pid));
		m_bSpecDiagSuppressLogged = false;
		m_sSpecDiagLastWatchdogSkip = "";
		GetGame().GetCallqueue().Remove(EnforceSpectatorCamera);
		GetGame().GetMenuManager().CloseMenuByPreset(ChimeraMenuPreset.SpectatorMenu);
		RestoreSpectatorScreenEffects();
		SCR_EntityHelper.DeleteEntityAndChildren(m_Camera);
		m_Camera = null;
	}

	// Body-less spectator camera watchdog: the player keeps their dead CORPSE as the controlled entity,
	// whose death-cam (and the editor/world/preview cameras) try to grab the view. While spectating,
	// re-assert the free spectator camera as the active one. Ported from LiteLobby (EnforceSpectatorCamera).
	protected void StartSpectatorCameraWatchdog()
	{
		GetGame().GetCallqueue().Remove(EnforceSpectatorCamera);
		GetGame().GetCallqueue().CallLater(EnforceSpectatorCamera, 500, true);
		GetGame().GetCallqueue().CallLater(EnforceSpectatorCamera, 0, false);
	}
	protected	void EnforceSpectatorCamera()
	{
		if (!m_Camera)
		{
			GetGame().GetCallqueue().Remove(EnforceSpectatorCamera);
			return;
		}
		MenuManager menuManager = GetGame().GetMenuManager();
		if (!menuManager)
			return;

		MenuBase topMenu = menuManager.GetTopMenu();
		// No menu at all (a stage preview closed over us): the spectator menu IS this player's GAME
		// view - restore it, then re-take the camera below.
		if (!topMenu && !menuManager.IsAnyDialogOpen())
		{
			if (!menuManager.FindMenuByPreset(ChimeraMenuPreset.SpectatorMenu))
			{
				PrintFormat("[PS_SpecDiag] Watchdog: no top menu, SpectatorMenu missing - reopening");
				menuManager.OpenMenu(ChimeraMenuPreset.SpectatorMenu);
			}
		}
		// A fullscreen menu other than the spectator or fade-to-game screen is on top (lobby/briefing/map
		// opened over us): ownership is irrelevant while it covers the screen - decide again next tick.
		// FadeToGame is excluded: on reconnect SwitchToMenu(GAME) opens it on top of SpectatorMenu, and
		// if we skip suppression during the 1s fade, vanilla's death/bleeding effects re-assert and the
		// player sees a persistent black screen.
		else if (topMenu && !topMenu.IsInherited(PS_SpectatorMenu) && !topMenu.IsInherited(PS_FadeToGame))
		{
			string skipReason = topMenu.ClassName();
			if (m_sSpecDiagLastWatchdogSkip != skipReason)
			{
				m_sSpecDiagLastWatchdogSkip = skipReason;
				PrintFormat("[PS_SpecDiag] Watchdog: SKIP - topMenu=%1 blocks spectator (neither SpectatorMenu nor FadeToGame)", skipReason);
			}
			return;
		}

		// An opened editor grabs the camera every frame - close it (reopening GM stays one key away).
		SCR_EditorManagerEntity editorManager = SCR_EditorManagerEntity.GetInstance();
		if (editorManager && editorManager.IsOpened())
		{
			if (editorManager.IsInTransition())
				return;
			PrintFormat("[PS_SpecDiag] Watchdog: closing editor to reclaim camera");
			editorManager.Close(false);
			return;
		}

		CameraManager cameraManager = GetGame().GetCameraManager();
		if (!cameraManager)
			return;
		CameraBase currentCam = cameraManager.CurrentCamera();
		if (currentCam != m_Camera)
		{
			string camName = "null";
			if (currentCam) camName = currentCam.ClassName();
			PrintFormat("[PS_SpecDiag] Watchdog: camera stolen by %1 - reclaiming", camName);
			cameraManager.SetCamera(CameraBase.Cast(m_Camera));
		}

		// Keep third-party screen effects suppressed while the spectator camera is active.
		// Effects like LMSuppression can re-register on camera changes; this catches them.
		SuppressSpectatorScreenEffects();

	}

	// ---- Screen effect suppression for spectator camera ----
	// When spectating, the player controls their dead corpse. Both vanilla and third-party screen
	// effects persist because the corpse's damage state (burning, bleeding, dead) is still active.
	// We clear ALL known post-process effect priorities and hide ALL known screen effect HUD widgets.
	// All lookups are null-checked, so this is a no-op for effects that aren't present.
	//
	// Vanilla post-process priorities (from Arma Reforger API 1.7.0.54):
	//   5 = Colors (SCR_DesaturationEffect — blood loss desaturation)
	//   6 = RadialBlur (SCR_StaminaBlurEffect — stamina blur)
	//   7 = GaussFilter (SCR_DamageBlurEffect — damage blur)
	//   9 = ChromAber (SCR_RegenerationScreenEffect — chromatic aberration)
	// LMSuppression post-process priorities:
	//   18 = RadialBlur (LM_SuppressionScreenEffect)
	//   19 = Colors (LM_SuppressionScreenEffect)
	protected void SuppressSpectatorScreenEffects()
	{
		// Clear ALL known camera post-process effects via the world-level API
		BaseWorld world = GetGame().GetWorld();
		if (world)
		{
			int camId = world.GetCurrentCameraId();
			// Vanilla effects
			world.SetCameraPostProcessEffect(camId, 5, PostProcessEffectType.None, "");	// Desaturation
			world.SetCameraPostProcessEffect(camId, 6, PostProcessEffectType.None, "");	// Stamina blur
			world.SetCameraPostProcessEffect(camId, 7, PostProcessEffectType.None, "");	// Damage blur
			world.SetCameraPostProcessEffect(camId, 9, PostProcessEffectType.None, "");	// Chromatic aberration
			// LMSuppression effects
			world.SetCameraPostProcessEffect(camId, 18, PostProcessEffectType.None, "");	// Suppression radial blur
			world.SetCameraPostProcessEffect(camId, 19, PostProcessEffectType.None, "");	// Suppression color
			if (!m_bSpecDiagSuppressLogged)
				PrintFormat("[PS_SpecDiag] Suppress: cleared post-process camId=%1 (prio 5,6,7,9,18,19)", camId);
		}

		// Hide ALL known screen effect HUD widgets
		WorkspaceWidget workspace = GetGame().GetWorkspace();
		if (!workspace)
			return;

		// Diag mode on first call only — logs widget visibility/opacity before hiding.
		// Subsequent watchdog ticks (every 500ms) call KillAndHideWidget silently.
		bool diag = !m_bSpecDiagSuppressLogged;

		// Vanilla widgets — StopAllAnimations first so AnimateWidget (which runs every frame)
		// can't re-drive opacity after we hide. SCR_DeathScreenEffect and SCR_BleedingScreenEffect
		// mods prevent new animations from starting, but animations already in-flight must be killed.
		KillAndHideWidget(workspace, "DeathOverlay", diag);
		KillAndHideWidget(workspace, "DeathBlackOut", diag);
		KillAndHideWidget(workspace, "BloodVignette1", diag);
		KillAndHideWidget(workspace, "BloodVignette2", diag);
		KillAndHideWidget(workspace, "BleedingBlackOut", diag);
		KillAndHideWidget(workspace, "UnconOverlay", diag);
		KillAndHideWidget(workspace, "SuppressionVignette", diag);
		KillAndHideWidget(workspace, "DrowningVignette", diag);
		KillAndHideWidget(workspace, "DrowningBlackOut", diag);

		// LMSuppression widgets
		KillAndHideWidget(workspace, "LM_SuppressionVignette", diag);
		KillAndHideWidget(workspace, "LM_SuppressionFlinch", diag);

		if (diag)
			m_bSpecDiagSuppressLogged = true;
	}

	protected void RestoreSpectatorScreenEffects()
	{
		WorkspaceWidget workspace = GetGame().GetWorkspace();
		if (!workspace)
			return;

		PrintFormat("[PS_SpecDiag] Restore: showing all screen effect widgets");

		// Vanilla widgets
		ShowWidget(workspace, "DeathOverlay");
		ShowWidget(workspace, "DeathBlackOut");
		ShowWidget(workspace, "BloodVignette1");
		ShowWidget(workspace, "BloodVignette2");
		ShowWidget(workspace, "BleedingBlackOut");
		ShowWidget(workspace, "UnconOverlay");
		ShowWidget(workspace, "SuppressionVignette");
		ShowWidget(workspace, "DrowningVignette");
		ShowWidget(workspace, "DrowningBlackOut");

		// LMSuppression widgets
		ShowWidget(workspace, "LM_SuppressionVignette");
		ShowWidget(workspace, "LM_SuppressionFlinch");
	}

	protected void KillAndHideWidget(WorkspaceWidget workspace, string name, bool diag = false)
	{
		Widget w = workspace.FindAnyWidget(name);
		if (!w)
			return;
		if (diag)
		{
			bool wasVisible = w.IsVisible();
			float opacity = w.GetOpacity();
			AnimateWidget.StopAllAnimations(w);
			w.SetVisible(false);
			if (wasVisible || opacity > 0.01)
				PrintFormat("[PS_SpecDiag] Suppress widget: %1 wasVisible=%2 opacity=%3 -> hidden", name, wasVisible, opacity);
		}
		else
		{
			AnimateWidget.StopAllAnimations(w);
			w.SetVisible(false);
		}
	}

	protected void ShowWidget(WorkspaceWidget workspace, string name)
	{
		Widget w = workspace.FindAnyWidget(name);
		if (w)
			w.SetVisible(true);
	}

	// Force change game state
	void ForceGameStart()
	{
		Rpc(RPC_ForceGameStart)
	}
	[RplRpc(RplChannel.Reliable, RplRcver.Server)]
	protected void RPC_ForceGameStart()
	{
		// only admins can force start
		PlayerManager playerManager = GetGame().GetPlayerManager();
		PlayerController thisPlayerController = PlayerController.Cast(GetOwner());
		EPlayerRole playerRole = playerManager.GetPlayerRoles(thisPlayerController.GetPlayerId());
		if (!SCR_Global.IsAdmin(thisPlayerController.GetPlayerId()))
		{
			PrintFormat("[PS_AntiCheat] ADMIN_ATTEMPT: %1 action=ForceGameStart",
				PS_GameModeCoop.PS_AntiCheatPlayerIdentity(thisPlayerController.GetPlayerId()));
			return;
		}

		PS_GameModeCoop gameMode = PS_GameModeCoop.Cast(GetGame().GetGameMode());
		if (gameMode.GetState() == SCR_EGameModeState.PREGAME)
			gameMode.StartGameMode();
	}

	void ForceSwitch(int playerId)
	{
		Rpc(RPC_ForceSwitch, playerId);
	}
	/**
	 * @issue BUG-108
	 * @cause RPC_ForceSwitch accepted any target playerId without verifying caller identity or admin role.
	 * @solution Allow only self or IsAdminCaller(); reject invalid non-admin target IDs and log attempts.
	 */
	[RplRpc(RplChannel.Reliable, RplRcver.Server)]
	void RPC_ForceSwitch(int playerId)
	{
		PlayerController thisPlayerController = PlayerController.Cast(GetOwner());
		if (!thisPlayerController)
			return;
		int callerId = thisPlayerController.GetPlayerId();
		bool isAdmin = IsAdminCaller();
		if (!isAdmin && playerId != callerId)
		{
			PrintFormat("[PS_AntiCheat] ADMIN_ATTEMPT: %1 action=ForceSwitch target=%2",
				PS_GameModeCoop.PS_AntiCheatPlayerIdentity(callerId), playerId);
			return;
		}
		if (!isAdmin && playerId <= 0)
			return;

		PS_PlayableManager playableManager = PS_PlayableManager.GetInstance();
		if (playableManager)
			playableManager.ForceSwitch(playerId);
	}

	// Server: ask the owning client to enter the spectator camera/menu. Used on death - the player
	// keeps their corpse as the controlled entity, so no control change fires the client trigger.
	void EnterSpectatorOwner()
	{
		// Listen host: Rpc() never executes on the sending machine, so call directly there.
		if (GetGame().GetPlayerController() == GetOwner())
			RPC_EnterSpectator();
		else
			Rpc(RPC_EnterSpectator);
	}
	[RplRpc(RplChannel.Reliable, RplRcver.Owner)]
	void RPC_EnterSpectator()
	{
		PlayerController pc = PlayerController.Cast(GetOwner());
		if (pc)
		{
			SCR_VONController vonController = SCR_VONController.Cast(pc.FindComponent(SCR_VONController));
			IEntity controlledEntity = pc.GetControlledEntity();
			if (vonController && controlledEntity)
			{
				SCR_VoNComponent controlledVoN = vonController.GetVONComponent();
				SCR_VoNComponent bodyVoN = SCR_VoNComponent.Cast(controlledEntity.FindComponent(SCR_VoNComponent));
				if (controlledVoN && controlledVoN == bodyVoN)
					vonController.SetVONComponent(null);
			}
		}

		IEntity corpse;
		if (pc)
			corpse = pc.GetControlledEntity();
		int pid = 0;
		if (pc) pid = pc.GetPlayerId();
		bool isMenuSpeaker = SCR_VoNComponent.PS_IsMenuSpeaker(pid);
		string corpseState = "null";
		if (corpse)
		{
			SCR_DamageManagerComponent dmg = SCR_DamageManagerComponent.Cast(corpse.FindComponent(SCR_DamageManagerComponent));
			string dmgStateStr = "noDmg";
			if (dmg) dmgStateStr = dmg.GetState().ToString();
			corpseState = "entity=" + corpse.GetPrefabData().GetPrefabName() + " dmgState=" + dmgStateStr;
		}
		PrintFormat("[PS_SpecDiag] RPC_EnterSpectator: player=%1 isMenuSpeaker=%2 corpse=(%3)", pid, isMenuSpeaker, corpseState);

		// Dead -> menu speaker: refresh the menu talking device (death does not change the controlled
		// entity, so OnControlledEntityChanged would not fire this).
		PS_MenuVoN.Refresh();

		// Open the spectator camera/menu, starting at the corpse if we still control it.
		SwitchToObserver(corpse);

		// The corpse's dead life-state and the released playable slot replicate on a path that is NOT
		// ordered with this RPC, so PS_IsMenuSpeaker can still read FALSE for a frame or two right here.
		// Refresh() would then deactivate the menu device and never re-trigger (control does not change
		// while spectating) - the spectator could neither speak nor hear. Re-run it after the state has
		// settled so it activates reliably.
		GetGame().GetCallqueue().Remove(RefreshMenuVoNRetry);
		GetGame().GetCallqueue().CallLater(RefreshMenuVoNRetry, 300, false);
		GetGame().GetCallqueue().CallLater(RefreshMenuVoNRetry, 1200, false);
	}
	protected void RefreshMenuVoNRetry()
	{
		PS_MenuVoN.Refresh();
	}

	// Get controll on selected playable entity
	void ApplyPlayable()
	{
		PlayerController thisPlayerController = PlayerController.Cast(GetOwner());
		PS_PlayableManager playableManager = PS_PlayableManager.GetInstance();
		if (!playableManager)
			return;
		int pid = thisPlayerController.GetPlayerId();
		RplId assignedPlayable = playableManager.GetPlayableByPlayer(pid);
		bool hasSlot = assignedPlayable != RplId.Invalid();
		PrintFormat("[PS_SpecDiag] ApplyPlayable: player=%1 hasSlot=%2 playableId=%3 isMenuSpeaker=%4",
			pid, hasSlot, assignedPlayable, SCR_VoNComponent.PS_IsMenuSpeaker(pid));
		if (!hasSlot)
			SwitchToObserver(null);
		Rpc(RPC_ApplyPlayable);
	}
	[RplRpc(RplChannel.Reliable, RplRcver.Server)]
	protected void RPC_ApplyPlayable()
	{
		PS_PlayableManager playableManager = PS_PlayableManager.GetInstance();
		PlayerController playerController = PlayerController.Cast(GetOwner());
		PS_GameModeCoop gameMode = PS_GameModeCoop.Cast(GetGame().GetGameMode());
		playableManager.ApplyPlayable(playerController.GetPlayerId());
	}

	void UnpinPlayer(int playerId)
	{
		Rpc(RPC_UnpinPlayer, playerId)
	}
	[RplRpc(RplChannel.Reliable, RplRcver.Server)]
	protected void RPC_UnpinPlayer(int playerId)
	{
		PlayerManager playerManager = GetGame().GetPlayerManager();
		PlayerController thisPlayerController = PlayerController.Cast(GetOwner());
		if (!SCR_Global.IsAdmin(thisPlayerController.GetPlayerId()))
		{
			PrintFormat("[PS_AntiCheat] ADMIN_ATTEMPT: %1 action=UnpinPlayer target=%2",
				PS_GameModeCoop.PS_AntiCheatPlayerIdentity(thisPlayerController.GetPlayerId()),
				playerId);
			return;
		}

		PS_PlayableManager playableManager = PS_PlayableManager.GetInstance();
		playableManager.SetPlayerPin(playerId, false);
	}

	void PinPlayer(int playerId)
	{
		Rpc(RPC_PinPlayer, playerId)
	}
	[RplRpc(RplChannel.Reliable, RplRcver.Server)]
	protected void RPC_PinPlayer(int playerId)
	{
		PlayerManager playerManager = GetGame().GetPlayerManager();
		PlayerController thisPlayerController = PlayerController.Cast(GetOwner());
		if (!SCR_Global.IsAdmin(thisPlayerController.GetPlayerId()))
		{
			PrintFormat("[PS_AntiCheat] ADMIN_ATTEMPT: %1 action=PinPlayer target=%2",
				PS_GameModeCoop.PS_AntiCheatPlayerIdentity(thisPlayerController.GetPlayerId()),
				playerId);
			return;
		}

		PS_PlayableManager playableManager = PS_PlayableManager.GetInstance();
		playableManager.SetPlayerPin(playerId, true);
	}

	void KickPlayer(int playerId)
	{
		Rpc(RPC_KickPlayer, playerId)
	}
	/**
	 * @issue BUG-129
	 * @cause playerRole == EPlayerRole.NONE allowed GAME_MASTER players to kick others.
	 * @solution Gate strictly with IsAdminCaller().
	 */
	[RplRpc(RplChannel.Reliable, RplRcver.Server)]
	protected void RPC_KickPlayer(int playerId)
	{
		PlayerManager playerManager = GetGame().GetPlayerManager();
		PlayerController thisPlayerController = PlayerController.Cast(GetOwner());
		if (!playerManager || !thisPlayerController)
			return;

		if (!IsAdminCaller())
		{
			PrintFormat("[PS_AntiCheat] ADMIN_ATTEMPT: %1 action=KickPlayer target=%2",
				PS_GameModeCoop.PS_AntiCheatPlayerIdentity(thisPlayerController.GetPlayerId()),
				playerId);
			return;
		}

		playerManager.KickPlayer(playerId, PlayerManagerKickReason.KICK, 0);
	}

	void LeaderReleaseSlot_C(int playerId)
	{
		Rpc(RpcAsk_LeaderReleaseSlot, playerId);
	}
	/**
	 * @issue BUG-109, BUG-129
	 * @cause Squad leaders had no authorized path to free a member's lobby slot, while the admin-only
	 *        cross-player RPCs must stay closed (spec 044).
	 * @solution Single server-authoritative release: authorize once (admin or squad leader of an
	 *        unpinned member of the same slot faction and group in SLOTSELECTION/BRIEFING; the
	 *        target's admin role does not override squad leadership), then perform every mutation
	 *        here so a mid-sequence rejection cannot leave partial state.
	 */
	[RplRpc(RplChannel.Reliable, RplRcver.Server)]
	protected void RpcAsk_LeaderReleaseSlot(int playerId)
	{
		PS_PlayableManager playableManager = PS_PlayableManager.GetInstance();
		PlayerController thisPlayerController = PlayerController.Cast(GetOwner());
		PS_GameModeCoop gameModeCoop = PS_GameModeCoop.Cast(GetGame().GetGameMode());
		if (!Replication.IsServer() || !playableManager || !thisPlayerController || !gameModeCoop)
			return;

		int callerId = thisPlayerController.GetPlayerId();
		bool isAdmin = IsAdminCaller();
		if (!isAdmin && !playableManager.CanLeaderReleaseSlot_S(callerId, playerId, gameModeCoop.GetState()))
		{
			PrintFormat("[PS_AntiCheat] LEADER_ATTEMPT: %1 action=ReleaseSlot target=%2 state=%3",
				PS_GameModeCoop.PS_AntiCheatPlayerIdentity(callerId), playerId, gameModeCoop.GetState());
			return;
		}

		PS_VoNRoomsManager vonManager = PS_VoNRoomsManager.GetInstance();
		if (vonManager)
			vonManager.SetPlayerChannel_S(playerId, PS_VoNRoomsManager.GetLobbyChannelKey());
		playableManager.SetPlayerFactionKey(playerId, "");
		PlayerManager playerManager = GetGame().GetPlayerManager();
		bool connected = playerManager && playerManager.IsPlayerConnected(playerId);
		if (connected)
		{
			playableManager.SetPlayerState(playerId, PS_EPlayableControllerState.NotReady);
			if (callerId != playerId)
				playableManager.NotifyKick(playerId);
		}
		// Releasing a disconnected slot keeps Disconected state so RPC_SetPlayerPlayable prunes the
		// stale per-playerId maps instead of leaving them behind.
		playableManager.SetPlayerPlayable(playerId, RplId.Invalid());
	}

	// -------------------- Slot swap & squad leader transfer ---------------------
	void RequestSlotSwap_C(int targetPlayerId)
	{
		Rpc(RpcAsk_RequestSlotSwap, targetPlayerId);
	}

	[RplRpc(RplChannel.Reliable, RplRcver.Server)]
	protected void RpcAsk_RequestSlotSwap(int targetPlayerId)
	{
		PS_PlayableManager playableManager = PS_PlayableManager.GetInstance();
		PlayerController thisPlayerController = PlayerController.Cast(GetOwner());
		if (!Replication.IsServer() || !playableManager || !thisPlayerController)
			return;

		playableManager.RequestSlotSwap_S(thisPlayerController.GetPlayerId(), targetPlayerId);
	}

	void RespondSlotSwap_C(int requestId, bool accept, bool ignoreSender)
	{
		Rpc(RpcAsk_RespondSlotSwap, requestId, accept, ignoreSender);
	}

	[RplRpc(RplChannel.Reliable, RplRcver.Server)]
	protected void RpcAsk_RespondSlotSwap(int requestId, bool accept, bool ignoreSender)
	{
		PS_PlayableManager playableManager = PS_PlayableManager.GetInstance();
		PlayerController thisPlayerController = PlayerController.Cast(GetOwner());
		if (!Replication.IsServer() || !playableManager || !thisPlayerController)
			return;

		playableManager.RespondSlotSwap_S(thisPlayerController.GetPlayerId(), requestId, accept, ignoreSender);
	}

	void SendSlotSwapOfferOwner_S(int requestId, int senderPlayerId, RplId senderPlayableId, RplId targetPlayableId, bool isLeaderTransfer, int timeoutSec)
	{
		if (GetGame().GetPlayerController() == GetOwner())
			RpcDo_ReceiveSlotSwapOffer(requestId, senderPlayerId, senderPlayableId, targetPlayableId, isLeaderTransfer, timeoutSec);
		else
			Rpc(RpcDo_ReceiveSlotSwapOffer, requestId, senderPlayerId, senderPlayableId, targetPlayableId, isLeaderTransfer, timeoutSec);
	}

	[RplRpc(RplChannel.Reliable, RplRcver.Owner)]
	protected void RpcDo_ReceiveSlotSwapOffer(int requestId, int senderPlayerId, RplId senderPlayableId, RplId targetPlayableId, bool isLeaderTransfer, int timeoutSec)
	{
		PS_SlotSwapDialog.OpenOffer(requestId, senderPlayerId, senderPlayableId, targetPlayableId, isLeaderTransfer, timeoutSec);
	}

	void CloseSlotSwapOfferOwner_S(int requestId, string reasonKey)
	{
		if (GetGame().GetPlayerController() == GetOwner())
			RpcDo_CloseSlotSwapOffer(requestId, reasonKey);
		else
			Rpc(RpcDo_CloseSlotSwapOffer, requestId, reasonKey);
	}

	[RplRpc(RplChannel.Reliable, RplRcver.Owner)]
	protected void RpcDo_CloseSlotSwapOffer(int requestId, string reasonKey)
	{
		PS_SlotSwapDialog.ForceCloseOffer(requestId);
	}

	void NotifySlotSwapResultOwner_S(string messageKey, int otherPlayerId, int extraInt)
	{
		if (GetGame().GetPlayerController() == GetOwner())
			RpcDo_NotifySlotSwapResult(messageKey, otherPlayerId, extraInt);
		else
			Rpc(RpcDo_NotifySlotSwapResult, messageKey, otherPlayerId, extraInt);
	}

	[RplRpc(RplChannel.Reliable, RplRcver.Owner)]
	protected void RpcDo_NotifySlotSwapResult(string messageKey, int otherPlayerId, int extraInt)
	{
		if (messageKey == "")
			return;

		SCR_ChatPanelManager chatPanelManager = SCR_ChatPanelManager.GetInstance();
		if (!chatPanelManager)
			return;
		ChatCommandInvoker invoker = chatPanelManager.GetCommandInvoker("lmsg");
		if (!invoker)
			return;

		PS_PlayableManager playableManager = PS_PlayableManager.GetInstance();
		string otherName = "";
		if (playableManager && otherPlayerId > 0)
			otherName = PS_PlayersHelper.StripMarkup(playableManager.GetPlayerName(otherPlayerId));

		string formatted;
		if (messageKey == "#PS-Lobby_SlotSwapCooldown")
			formatted = WidgetManager.Translate(messageKey, otherName, extraInt.ToString());
		else if (otherName != "")
			formatted = WidgetManager.Translate(messageKey, otherName);
		else
			formatted = WidgetManager.Translate(messageKey);

		invoker.Invoke(null, formatted);
	}

	void SendSlotSwapChatAnnouncementOwner_S(int targetPlayerId, RplId oldSenderPlayableId, RplId newSenderPlayableId)
	{
		if (GetGame().GetPlayerController() == GetOwner())
			RpcDo_SendSlotSwapChatAnnouncement(targetPlayerId, oldSenderPlayableId, newSenderPlayableId);
		else
			Rpc(RpcDo_SendSlotSwapChatAnnouncement, targetPlayerId, oldSenderPlayableId, newSenderPlayableId);
	}

	[RplRpc(RplChannel.Reliable, RplRcver.Owner)]
	protected void RpcDo_SendSlotSwapChatAnnouncement(int targetPlayerId, RplId oldSenderPlayableId, RplId newSenderPlayableId)
	{
		PlayerController pc = PlayerController.Cast(GetOwner());
		if (!pc)
			pc = GetGame().GetPlayerController();
		if (!pc)
			return;

		SCR_ChatComponent chatComp = SCR_ChatComponent.Cast(pc.FindComponent(SCR_ChatComponent));
		if (!chatComp)
			return;

		int globalChannelId = FindGlobalChatChannelId(chatComp);
		if (globalChannelId < 0)
			return;

		PS_PlayableManager playableManager = PS_PlayableManager.GetInstance();
		if (!playableManager)
			return;

		PS_PlayableContainer oldPlayable = playableManager.GetPlayableById(oldSenderPlayableId);
		PS_PlayableContainer newPlayable = playableManager.GetPlayableById(newSenderPlayableId);
		if (!oldPlayable || !newPlayable)
			return;

		string targetName = "";
		if (targetPlayerId > 0)
		{
			targetName = PS_PlayersHelper.StripMarkup(playableManager.GetPlayerName(targetPlayerId));
			if (targetName == "" && GetGame().GetPlayerManager())
				targetName = PS_PlayersHelper.StripMarkup(GetGame().GetPlayerManager().GetPlayerName(targetPlayerId));
		}
		if (targetName == "")
			targetName = targetPlayerId.ToString();

		string oldSide = FormatSlotSwapChatSide(playableManager, oldSenderPlayableId, oldPlayable);
		string newSide = FormatSlotSwapChatSide(playableManager, newSenderPlayableId, newPlayable);

		FactionKey oldFactionKey = oldPlayable.GetFactionKey();
		FactionKey newFactionKey = newPlayable.GetFactionKey();

		string message;
		if (oldFactionKey != "" && newFactionKey != "" && oldFactionKey != newFactionKey)
		{
			string factionName = newFactionKey;
			SCR_Faction newFaction = newPlayable.GetFaction();
			if (newFaction && newFaction.GetFactionName() != "")
				factionName = WidgetManager.Translate(newFaction.GetFactionName());

			message = WidgetManager.Translate("#PS-Lobby_SlotSwapChatFaction", factionName, oldSide, targetName, newSide);
		}
		else
		{
			message = WidgetManager.Translate("#PS-Lobby_SlotSwapChat", oldSide, targetName, newSide);
		}

		if (message != "")
			chatComp.SendMessage(message, globalChannelId);
	}

	protected string FormatSlotSwapChatSide(PS_PlayableManager playableManager, RplId playableId, PS_PlayableContainer playable)
	{
		string slotName = "";
		if (playable)
		{
			string rawSlotName = playable.GetName();
			if (rawSlotName != "")
				slotName = WidgetManager.Translate(rawSlotName);
		}
		if (slotName == "")
		{
			string roleName = playableManager.GetPlayableRoleName(playableId);
			if (roleName != "")
				slotName = WidgetManager.Translate(roleName);
		}

		string groupName = "";
		SCR_AIGroup group = playableManager.GetPlayerGroupByPlayable(playableId);
		if (group)
			groupName = PS_GroupHelper.GetGroupFullName(group);

		if (groupName != "" && slotName != "")
			return groupName + " - " + slotName;
		if (groupName != "")
			return groupName;
		return slotName;
	}

	protected int FindGlobalChatChannelId(SCR_ChatComponent chatComp)
	{
		ScriptedChatEntity chatEntity = ScriptedChatEntity.Cast(GetGame().GetChat());
		if (!chatEntity)
			return -1;

		int fallbackId = -1;
		int channelCount = chatEntity.GetChannelsCount();
		for (int i = 0; i < channelCount; i++)
		{
			BaseChatChannel channel = chatEntity.GetChannel(i);
			if (!channel || channel.Type() != BaseChatChannel || !channel.IsAvailable(chatComp))
				continue;

			int channelId = chatEntity.GetChannelId(channel);
			if (channel.GetName() == "Global")
				return channelId;
			if (fallbackId < 0)
				fallbackId = channelId;
		}
		return fallbackId;
	}

	// -------------------- Set ---------------------
	void SetPlayerState(int playerId, PS_EPlayableControllerState state)
	{
		Rpc(RPC_SetPlayerState, playerId, state)
	}
	/**
	 * @issue BUG-129
	 * @cause playerRole == EPlayerRole.NONE allowed GAME_MASTER players to mutate another player's ready state.
	 * @solution Allow only self or IsAdminCaller().
	 */
	[RplRpc(RplChannel.Reliable, RplRcver.Server)]
	protected void RPC_SetPlayerState(int playerId, PS_EPlayableControllerState state)
	{
		PS_PlayableManager playableManager = PS_PlayableManager.GetInstance();
		PlayerController thisPlayerController = PlayerController.Cast(GetOwner());
		if (!playableManager || !thisPlayerController)
			return;

		if (thisPlayerController.GetPlayerId() != playerId && !IsAdminCaller())
			return;

		playableManager.SetPlayerState(playerId, state);
	}

	void SetPlayablePlayer(RplId playableId, int playerId)
	{
		Rpc(RPC_SetPlayablePlayer, playableId, playerId);
	}
	[RplRpc(RplChannel.Reliable, RplRcver.Server)]
	protected void RPC_SetPlayablePlayer(RplId playableId, int playerId)
	{
		PS_PlayableManager playableManager = PS_PlayableManager.GetInstance();
		PlayerController thisPlayerController = PlayerController.Cast(GetOwner());
		if (!playableManager || !thisPlayerController)
			return;
		int callerId = thisPlayerController.GetPlayerId();
		if (!SCR_Global.IsAdmin(callerId) || (playerId != -2 && playerId != -1))
		{
			PrintFormat("[PS_AntiCheat] ADMIN_ATTEMPT: %1 action=SetPlayablePlayer playableId=%2 value=%3",
				PS_GameModeCoop.PS_AntiCheatPlayerIdentity(callerId), playableId, playerId);
			return;
		}
		if (!playableManager.GetPlayableById(playableId))
			return;

		int holder = playableManager.GetPlayerByPlayable(playableId);
		if (playerId == -1)
		{
			if (holder == -2)
				playableManager.SetPlayablePlayer(playableId, -1);
			return;
		}
		if (holder == -2)
			return;
		if (holder > 0)
		{
			PlayerManager playerManager = GetGame().GetPlayerManager();
			bool connected = playerManager.IsPlayerConnected(holder);
			if (connected && holder != callerId)
				playableManager.NotifyKick(holder);
			if (connected)
				playableManager.SetPlayerState(holder, PS_EPlayableControllerState.NotReady);
			playableManager.SetPlayerPlayable(holder, RplId.Invalid());
			playableManager.SetPlayerPin(holder, false);
			if (connected)
			{
				PS_VoNRoomsManager vonManager = PS_VoNRoomsManager.GetInstance();
				if (vonManager)
					vonManager.QueueSlotChannelUpdate_S(holder);
			}
		}
		playableManager.SetPlayablePlayer(playableId, -2);
	}

	void SetPlayableVehicleLocked(RplId vehicleId, bool lock)
	{
		Rpc(RPC_SetPlayableVehicleLocked, vehicleId, lock);
	}
	[RplRpc(RplChannel.Reliable, RplRcver.Server)]
	protected void RPC_SetPlayableVehicleLocked(RplId vehicleId, bool lock)
	{
		PS_PlayableManager playableManager = PS_PlayableManager.GetInstance();
		
		PlayerController thisPlayerController = PlayerController.Cast(GetOwner());
		if (!SCR_Global.IsAdmin(thisPlayerController.GetPlayerId()))
		{
			PrintFormat("[PS_AntiCheat] ADMIN_ATTEMPT: %1 action=SetPlayableVehicleLocked vehicleId=%2 lock=%3",
				PS_GameModeCoop.PS_AntiCheatPlayerIdentity(thisPlayerController.GetPlayerId()),
				vehicleId, lock);
			return;
		}
		
		playableManager.SetPlayableVehicleLocked(vehicleId, lock);
	}
	
	void SetPlayerPlayable(int playerId, RplId playableId)
	{
		Rpc(RPC_SetPlayerPlayable, playerId, playableId);
	}
	/**
	 * @issue BUG-109, BUG-129
	 * @cause Missing caller-vs-target check, EPlayerRole.NONE bypass for GAME_MASTER, and unguarded playableContainer/character/damageManager dereferences.
	 * @solution Validate caller == target || IsAdminCaller() and pin before RplId.Invalid(), then null-guard container/component/character/damageManager.
	 */
	[RplRpc(RplChannel.Reliable, RplRcver.Server)]
	protected void RPC_SetPlayerPlayable(int playerId, RplId playableId)
	{
		PS_PlayableManager playableManager = PS_PlayableManager.GetInstance();
		PlayerController thisPlayerController = PlayerController.Cast(GetOwner());
		if (!playableManager || !thisPlayerController)
			return;

		int callerId = thisPlayerController.GetPlayerId();
		bool isAdmin = IsAdminCaller();

		if (callerId != playerId && !isAdmin)
		{
			PrintFormat("[PS_AntiCheat] ADMIN_ATTEMPT: %1 action=SetPlayerPlayable target=%2",
				PS_GameModeCoop.PS_AntiCheatPlayerIdentity(callerId), playerId);
			return;
		}

		// You can't change playable if pinned and not admin
		if (playableManager.GetPlayerPin(playerId) && !isAdmin)
			return;

		// don't check other staff if empty playable
		if (playableId == RplId.Invalid()) {
			if (playerId != callerId)
				playableManager.NotifyKick(playerId);
			playableManager.SetPlayerPlayable(playerId, playableId);
			PS_VoNRoomsManager vonManager = PS_VoNRoomsManager.GetInstance();
			if (vonManager)
				vonManager.QueueSlotChannelUpdate_S(playerId);
			return;
		}

		// Check faction balance
		PS_GameModeCoop gameModeCoop = PS_GameModeCoop.Cast(GetGame().GetGameMode());
		PS_PlayableContainer playableContainer = playableManager.GetPlayableById(playableId);
		if (!playableContainer)
			return;

		FactionKey factionKey = playableContainer.GetFactionKey();
		if (playerId >= 0 && !isAdmin && gameModeCoop && !gameModeCoop.CanJoinFaction(factionKey, playableManager.GetPlayerFactionKey(playerId)))
			return;

		if (playerId >= 0 && !isAdmin && gameModeCoop && !gameModeCoop.PS_DefenseRotationAllowsJoin_S(playerId, factionKey))
		{
			PrintFormat("[PS_DefenseRotation] DENY: %1 action=SetPlayerPlayable faction=%2",
				PS_GameModeCoop.PS_AntiCheatPlayerIdentity(callerId), factionKey);
			return;
		}

		PS_PlayableComponent playableComp = playableContainer.GetPlayableComponent();
		if (!playableComp)
			return;
		SCR_ChimeraCharacter playableCharacter = SCR_ChimeraCharacter.Cast(playableComp.GetOwner());
		if (!playableCharacter)
			return;
		DamageManagerComponent damageManager = playableCharacter.GetDamageManager();
		if (!damageManager || damageManager.IsDestroyed())
			return;

		// Check is playable already selected or dead
		int curretPlayerId = playableManager.GetPlayerByPlayable(playableId);
		if (curretPlayerId != -1 && curretPlayerId != playerId)
			return;

		playableManager.SetPlayerPlayable(playerId, playableId);

		// Pin player if setted by admin
		if (isAdmin && playerId != callerId)
			playableManager.SetPlayerPin(playerId, true);
	}

	void SetObjectiveCompleteState(PS_Objective objective, bool complete)
	{
		RplId objectiveId = objective.GetRplId();
		Rpc(RPC_SetObjectiveCompleteState, objectiveId, complete);
	}
	[RplRpc(RplChannel.Reliable, RplRcver.Server)]
	void RPC_SetObjectiveCompleteState(RplId objectiveId, bool complete)
	{
		PlayerController playerController = PlayerController.Cast(GetOwner());
		PlayerManager playerManager = GetGame().GetPlayerManager();
		if (!playerController || !playerManager)
			return;

		int callerPlayerId = playerController.GetPlayerId();
		if (callerPlayerId <= 0)
			return;

		if (!IsAdminCaller())
		{
			PrintFormat("[PS_AntiCheat] ADMIN_ATTEMPT: %1 action=SetObjectiveCompleteState",
				PS_GameModeCoop.PS_AntiCheatPlayerIdentity(callerPlayerId));
			return;
		}

		PS_GameModeCoop gameMode = PS_GameModeCoop.Cast(GetGame().GetGameMode());
		if (!gameMode)
			return;

		PS_Objective objective = PS_Objective.Cast(Replication.FindItem(objectiveId));
		if (!objective)
			return;

		objective.SetCompleted(complete);
	}

	//! Owner -> Server: requests the player's current restricted static marker snapshot once ready.
	void PS_RequestRestrictedMarkerSnapshot_C()
	{
		Rpc(RPC_AskRestrictedMarkerSnapshot_S);
	}

	[RplRpc(RplChannel.Reliable, RplRcver.Server)]
	protected void RPC_AskRestrictedMarkerSnapshot_S()
	{
		if (!Replication.IsServer() || m_bPSRestrictedSnapshotRequested_S)
			return;

		PlayerController pc = PlayerController.Cast(GetOwner());
		if (!pc)
			return;

		int playerId = pc.GetPlayerId();
		if (playerId <= 0)
			return;

		m_bPSRestrictedSnapshotRequested_S = true;
		SCR_MapMarkerManagerComponent markerManager = SCR_MapMarkerManagerComponent.GetInstance();
		if (markerManager)
			markerManager.PS_SendRestrictedSnapshotToPlayer_S(playerId);
	}

	//! Server -> Owner: delivers one chunk of a generation/revision-tagged restricted marker snapshot.
	void PS_SendRestrictedMarkerChunk_S(PS_StaticMarkerSnapshotChunk chunk)
	{
		if (!Replication.IsServer() || !chunk)
			return;

		Rpc(RPC_ReceiveRestrictedMarkerChunk_O, chunk);
	}

	[RplRpc(RplChannel.Reliable, RplRcver.Owner)]
	protected void RPC_ReceiveRestrictedMarkerChunk_O(PS_StaticMarkerSnapshotChunk chunk)
	{
		SCR_MapMarkerManagerComponent markerManager = SCR_MapMarkerManagerComponent.GetInstance();
		if (markerManager)
			markerManager.PS_OnReceiveRestrictedChunk_C(chunk);
	}

	//! Server -> Owner: versioned live addition of a restricted static marker.
	void PS_SendRestrictedAddMarker_S(SCR_MapMarkerBase marker, int generation, int revision)
	{
		if (!Replication.IsServer() || !marker)
			return;

		Rpc(RPC_ReceiveRestrictedAddMarker_O, marker, generation, revision);
	}

	[RplRpc(RplChannel.Reliable, RplRcver.Owner)]
	protected void RPC_ReceiveRestrictedAddMarker_O(SCR_MapMarkerBase marker, int generation, int revision)
	{
		SCR_MapMarkerManagerComponent markerManager = SCR_MapMarkerManagerComponent.GetInstance();
		if (markerManager && marker)
			markerManager.PS_OnReceiveRestrictedAdd_C(marker, generation, revision);
	}

	//! Server -> Owner: versioned live removal of a restricted static marker.
	void PS_SendRestrictedRemoveMarker_S(int markerID, int generation, int revision)
	{
		if (!Replication.IsServer())
			return;

		Rpc(RPC_ReceiveRestrictedRemoveMarker_O, markerID, generation, revision);
	}

	[RplRpc(RplChannel.Reliable, RplRcver.Owner)]
	protected void RPC_ReceiveRestrictedRemoveMarker_O(int markerID, int generation, int revision)
	{
		SCR_MapMarkerManagerComponent markerManager = SCR_MapMarkerManagerComponent.GetInstance();
		if (markerManager)
			markerManager.PS_OnReceiveRestrictedRemove_C(markerID, generation, revision);
	}
}

class PS_AdminRespawnWaitContext : Managed
{
	RplId m_TargetRplId;
	bool m_bInitPosition;
	bool m_bIsPlayableId;

	void PS_AdminRespawnWaitContext(RplId targetRplId, bool initPosition, bool isPlayableId)
	{
		m_TargetRplId = targetRplId;
		m_bInitPosition = initPosition;
		m_bIsPlayableId = isPlayableId;
	}
}
