modded enum ChimeraMenuPreset : ScriptMenuPresetEnum
{
	SpectatorMenu
}

class PS_SpectatorMenu: MenuBase
{
	static const ResourceName SPECTATOR_PING_ENTITY = "{142A242B49F28F6A}Prefabs/Spectator/SpectatorPingEntity.et";
	static const ResourceName SPECTATOR_PING_SOUND = "{C64C37176ED1AD1D}Sounds/Spectator/HonkSounds.acp";
	protected static const ResourceName DAMAGE_STATE_ICON_LAYOUT = "{19A8157C2CA02EFB}UI/layouts/Damage/DamageStateIcon.layout";
	protected static const ResourceName DAMAGE_STATE_CONFIG_PATH = "{01E150D909447632}Configs/Damage/DamageStateConfig.conf";
	protected static const float STATUS_CONDITION_ICON_SIZE = 24.0;
	protected static const float STATUS_TOOLTIP_OFFSET_X = 18.0;
	protected static const float STATUS_TOOLTIP_OFFSET_Y = 8.0;

	[Attribute(DAMAGE_STATE_CONFIG_PATH, desc: "Config to get visual data from", params: "conf class=SCR_DamageStateConfig")]
	protected ref SCR_DamageStateConfig m_DamageStateConfig;
	
	protected SCR_ChatPanel m_ChatPanel;
	
	InputManager m_InputManager;
	PS_GameModeCoop m_GameMode;
	PS_PlayableManager m_PlayableManager;
	
	static PS_SpectatorMenu s_SpectatorMenu;
	
	// Voice chat menu
	protected Widget m_wChat;
	protected Widget m_wVoiceChatList;
	protected Widget m_wOverlayFooter;
	protected Widget m_wEarlyAccessRoot;
	protected Widget m_wAlivePlayerList;
	protected Widget m_wSidesRatio;
	protected Widget m_wSidesRatioFrame;
	protected PS_SidesRation m_hSidesRation;
	protected Widget m_wKillListFrame;
	protected Widget m_wVoNOverlay;
	protected TextWidget m_wGameTimerText;
	protected PS_VoiceRoomsUI m_hVoiceChatList;
	protected SCR_ButtonBaseComponent m_hVoiceChatListPinButton;
	protected PS_AlivePlayerList m_hAlivePlayerList;
	protected PS_SpectatorSettingsDialog m_hSpectatorSettingsDialog;
	protected bool m_bApplyingSpectatorSettings;

	PS_AlivePlayerList GetAlivePlayerList()
	{
		return m_hAlivePlayerList;
	}
	protected SCR_ButtonBaseComponent m_hAlivePlayerListPinButton;
	protected PS_KillList m_hKillList;
	protected SCR_ButtonBaseComponent m_hKillListPinButton;
	
	protected PS_SpectatorLabelIcon m_LookTarget;
	
	SCR_InputButtonComponent m_bNavigationSwitchSpectatorUI;
	SCR_InputButtonComponent m_bNavigationSpectatorSettings;

	protected ResourceName m_rPlayableIconPath = "{EE28CD1CBCAED99D}UI/Spectator/SpectatorPlayableIcon.layout";
	protected FrameWidget m_wIconsFrame;
	
	protected FrameWidget m_wMapFrame;
	
	protected SCR_MapEntity m_MapEntity;
	
	protected ref map<PS_SpectatorLabel, PS_SpectatorLabel> m_mIconsList = new map<PS_SpectatorLabel, PS_SpectatorLabel>();
	
	protected vector m_vLastPingPosition;

	protected PS_SpectatorLabelIcon m_SelectedLabel;
	protected vector m_vSelectedPosition;
	// Entity under the cursor on a map marker, so right-click map jump can
	// stay out of the way of the marker context menu.
	protected IEntity m_MapMarkerHoveredEntity;

	// this menu is the overlay of both spectator cameras, so it drives the nameplate and X-Ray for either
	protected ref PS_SpectatorOutline m_SpectatorXRay = new PS_SpectatorOutline();
	protected PS_FirstPersonInfoPanelComponent m_FirstPersonPanel;
	protected float m_fLockedFirstPersonRetrySeconds;
	protected bool m_bCameraInputLocked;
	// the map currently open was opened by the watched player having theirs open, not by hand
	protected bool m_bMapOpenedByMirror;
	protected string m_sLastSpectatorLockDiagnostic;

	// Single shared hover status card (client-only, populated for the hovered character icon).
	protected Widget m_wStatusTooltip;
	protected RichTextWidget m_wStatusPlayerName;
	protected Widget m_wStatusHealthRow;
	protected TextWidget m_wStatusHealthValue;
	protected Widget m_wStatusHealthFill;
	protected Widget m_wStatusHealthEmpty;
	protected Widget m_wStatusBloodRow;
	protected TextWidget m_wStatusBloodValue;
	protected Widget m_wStatusBloodFill;
	protected Widget m_wStatusBloodEmpty;
	protected Widget m_wStatusConditionsRow;
	protected Widget m_wStatusConditionsIcons;
	protected TextWidget m_wStatusConditionsText;
	protected PS_SpectatorLabelIconCharacter m_StatusTooltipOwner;
	protected ref array<ref SCR_DamageStateInfo> m_aDamageStateUiInfo = {};
	protected ref array<EDamageType> m_aLastActiveDamageTypes = {};
	protected int m_iLastConditionMode = -1;
	protected bool m_bLastTooltipUnconscious = false;
	
	static void ResetTarget()
	{
		if (s_SpectatorMenu)
			s_SpectatorMenu.SetLookTarget(null);
	}
	
	protected static void OnShowPlayerList()
	{
		ArmaReforgerScripted.OpenPlayerList();
	}
	protected void OpenPauseMenu()
	{
		if (m_hSpectatorSettingsDialog && m_hSpectatorSettingsDialog.IsOpen())
		{
			m_hSpectatorSettingsDialog.Close();
			return;
		}

		if (!GetGame().GetMenuManager().IsAnyDialogOpen() && IsFocused())
			ArmaReforgerScripted.OpenPauseMenu();
	}
	
	void SetLookTarget(PS_SpectatorLabelIcon target)
	{
		m_LookTarget = target;
	}
	
	void SetSelectedTarget(PS_SpectatorLabelIcon target)
	{
		if (m_SelectedLabel)
			m_SelectedLabel.SetSelected(false);
		m_SelectedLabel = target;
		if (m_SelectedLabel)
			m_SelectedLabel.SetSelected(true);
	}

	void SetMapMarkerHovered(IEntity entity)
	{
		m_MapMarkerHoveredEntity = entity;
	}

	void ClearMapMarkerHovered(IEntity entity)
	{
		if (m_MapMarkerHoveredEntity == entity)
			m_MapMarkerHoveredEntity = null;
	}
	
	/*
		Watching someone means seeing what they see, and only the stream can offer that. Where the mission has
		it switched off the row falls back to the head lock the spectator had before the stream (FR-017).
	*/
	bool SetCameraCharacter(RplId rplId)
	{
		return RequestFirstPersonViewById(rplId, true);
	}

	bool IsFirstPersonSpectatorLocked_C()
	{
		return IsFirstPersonSpectatorLocked();
	}

	// Locked first-person spectators stay on their own side: true when the target faction is across
	// the spectator faction lock. False outside the lock, when the faction lock is off, and when the
	// watcher has no faction to lock to (the server's CanWatch allows the same cases).
	bool IsLockedSpectatorEnemyFaction(FactionKey targetFaction)
	{
		if (!IsFirstPersonSpectatorLocked() || !m_GameMode || !m_GameMode.GetSpectatorFactionLock() || !m_PlayableManager)
			return false;

		int playerId = SCR_PlayerController.GetLocalPlayerId();
		FactionKey watcherFaction = m_PlayableManager.GetSlotFactionForPlayer(playerId);
		if (watcherFaction.IsEmpty())
			watcherFaction = m_PlayableManager.GetPlayerFactionKeyRemembered(playerId);
		if (watcherFaction.IsEmpty())
			return false;

		return targetFaction != watcherFaction;
	}

	bool IsFirstPersonViewTargetCurrent(int targetPlayerId)
	{
		PS_FirstPersonSpectatorView view = PS_FirstPersonSpectatorView.GetInstance();
		return view && view.IsActive() && view.GetTargetPlayerId() == targetPlayerId;
	}
	
	void ReceivePing(int reporterId, vector position, RplId targetID)
	{
		SCR_NotificationsComponent.SendLocal(ENotification.EDITOR_PING_PLAYER, position, reporterId);
		SCR_UISoundEntity.SoundEvent("SOUND_LOBBY_HONK");
		
		m_vLastPingPosition = position;
		EntitySpawnParams params = new EntitySpawnParams();
		Math3D.MatrixIdentity3(params.Transform);
		params.Transform[3] = position;
		GetGame().SpawnEntityPrefabLocal(Resource.Load(SPECTATOR_PING_ENTITY), GetGame().GetWorld(), params);
	}
	
	override void OnMenuOpen()
	{
		s_SpectatorMenu = this;
		
		if (RplSession.Mode() == RplMode.Dedicated) {
			Close();
			return;
		}
		m_GameMode = PS_GameModeCoop.Cast(GetGame().GetGameMode());
		m_PlayableManager = PS_PlayableManager.GetInstance();
		
		m_wVoiceChatList = GetRootWidget().FindAnyWidget("VoiceChatFrame");
		if (m_wVoiceChatList)
		{
			m_hVoiceChatList = PS_VoiceRoomsUI.Cast(m_wVoiceChatList.FindHandler(PS_VoiceRoomsUI));
			if (m_hVoiceChatList)
				m_hVoiceChatList.SetSpectatorContext(true);
			Widget voicePin = m_wVoiceChatList.FindAnyWidget("PinButton");
			if (voicePin)
				m_hVoiceChatListPinButton = SCR_ButtonBaseComponent.Cast(voicePin.FindHandler(SCR_ButtonBaseComponent));
		}
		
		m_wAlivePlayerList = GetRootWidget().FindAnyWidget("AlivePlayersList");
		if (m_wAlivePlayerList)
		{
			m_hAlivePlayerList = PS_AlivePlayerList.Cast(m_wAlivePlayerList.FindHandler(PS_AlivePlayerList));
			Widget alivePin = m_wAlivePlayerList.FindAnyWidget("PinButton");
			if (alivePin)
				m_hAlivePlayerListPinButton = SCR_ButtonBaseComponent.Cast(alivePin.FindHandler(SCR_ButtonBaseComponent));
			if (m_hAlivePlayerList)
				m_hAlivePlayerList.SetSpectatorMenu(this);
		}
		
		m_wKillListFrame = GetRootWidget().FindAnyWidget("KillListFrame");
		if (m_wKillListFrame)
		{
			m_hKillList = PS_KillList.Cast(m_wKillListFrame.FindHandler(PS_KillList));
			Widget killPin = m_wKillListFrame.FindAnyWidget("PinButton");
			if (killPin)
				m_hKillListPinButton = SCR_ButtonBaseComponent.Cast(killPin.FindHandler(SCR_ButtonBaseComponent));
			if (m_hKillList)
				m_hKillList.OnSpectatorMenuOpen();
		}
		
		m_wOverlayFooter = GetRootWidget().FindAnyWidget("OverlayFooter");
		m_wEarlyAccessRoot = GetRootWidget().FindAnyWidget("EarlyAccessRoot");
		m_wIconsFrame = FrameWidget.Cast(GetRootWidget().FindAnyWidget("IconsFrame"));
		m_wMapFrame = FrameWidget.Cast(GetRootWidget().FindAnyWidget("MapFrame"));
		m_wSidesRatioFrame = GetRootWidget().FindAnyWidget("SidesRatioFrame");
		m_wSidesRatio = GetRootWidget().FindAnyWidget("SidesRatio");
		if (m_wSidesRatioFrame)
			m_hSidesRation = PS_SidesRation.Cast(SCR_WidgetTools.FindHandlerInChildren(m_wSidesRatioFrame, PS_SidesRation));
		m_wGameTimerText = TextWidget.Cast(GetRootWidget().FindAnyWidget("GameTimerText"));
		m_wVoNOverlay = GetRootWidget().FindAnyWidget("SpectatorVoNOverlay");
		m_hSpectatorSettingsDialog = PS_SpectatorSettingsDialog.Cast(SCR_WidgetTools.FindHandlerInChildren(GetRootWidget(), PS_SpectatorSettingsDialog));
		if (m_hSpectatorSettingsDialog)
			m_hSpectatorSettingsDialog.SetSpectatorMenu(this);

		if (m_hAlivePlayerListPinButton)
			m_hAlivePlayerListPinButton.m_OnToggled.Insert(OnSpectatorPinToggled);
		if (m_hVoiceChatListPinButton)
			m_hVoiceChatListPinButton.m_OnToggled.Insert(OnSpectatorPinToggled);
		if (m_hKillListPinButton)
			m_hKillListPinButton.m_OnToggled.Insert(OnSpectatorPinToggled);
		if (m_hAlivePlayerList)
			m_hAlivePlayerList.GetOnShowDead().Insert(OnShowDeadChanged);
		ApplySpectatorSettings();

		m_wStatusTooltip = GetRootWidget().FindAnyWidget("PS_StatusTooltip");
		if (m_wStatusTooltip)
		{
			m_wStatusPlayerName = RichTextWidget.Cast(m_wStatusTooltip.FindAnyWidget("PS_StatusPlayerName"));
			m_wStatusHealthRow = m_wStatusTooltip.FindAnyWidget("PS_StatusHealthRow");
			m_wStatusHealthValue = TextWidget.Cast(m_wStatusTooltip.FindAnyWidget("PS_StatusHealthValue"));
			m_wStatusHealthFill = m_wStatusTooltip.FindAnyWidget("PS_StatusHealthFill");
			m_wStatusHealthEmpty = m_wStatusTooltip.FindAnyWidget("PS_StatusHealthEmpty");
			m_wStatusBloodRow = m_wStatusTooltip.FindAnyWidget("PS_StatusBloodRow");
			m_wStatusBloodValue = TextWidget.Cast(m_wStatusTooltip.FindAnyWidget("PS_StatusBloodValue"));
			m_wStatusBloodFill = m_wStatusTooltip.FindAnyWidget("PS_StatusBloodFill");
			m_wStatusBloodEmpty = m_wStatusTooltip.FindAnyWidget("PS_StatusBloodEmpty");
			m_wStatusConditionsRow = m_wStatusTooltip.FindAnyWidget("PS_StatusConditionsRow");
			m_wStatusConditionsIcons = m_wStatusTooltip.FindAnyWidget("PS_StatusConditionsIcons");
			m_wStatusConditionsText = TextWidget.Cast(m_wStatusTooltip.FindAnyWidget("PS_StatusConditionsText"));
			FrameSlot.SetSizeToContent(m_wStatusTooltip, true);
			m_wStatusTooltip.SetVisible(false);
		}
		if (!m_DamageStateConfig)
			m_DamageStateConfig = SCR_DamageStateConfig.Cast(SCR_BaseContainerTools.CreateInstanceFromPrefab(DAMAGE_STATE_CONFIG_PATH));
		if (m_DamageStateConfig)
			m_DamageStateConfig.GetDamageStateInfoArray(m_aDamageStateUiInfo);
		
		m_bNavigationSwitchSpectatorUI = SCR_InputButtonComponent.Cast(GetRootWidget().FindAnyWidget("NavigationSwitchSpectatorUI").FindHandler(SCR_InputButtonComponent));
		m_bNavigationSwitchSpectatorUI.m_OnClicked.Insert(Action_SwitchSpectatorUI);

		Widget settingsNavButton = GetRootWidget().FindAnyWidget("NavigationSpectatorSettings");
		if (settingsNavButton)
		{
			m_bNavigationSpectatorSettings = SCR_InputButtonComponent.Cast(settingsNavButton.FindHandler(SCR_InputButtonComponent));
			if (m_bNavigationSpectatorSettings)
				m_bNavigationSpectatorSettings.m_OnClicked.Insert(Action_ToggleSpectatorSettings);
		}

		// by handler and not by name: embedding the panel in this layout renames its root
		m_FirstPersonPanel = PS_FirstPersonInfoPanelComponent.Cast(SCR_WidgetTools.FindHandlerInChildren(GetRootWidget(), PS_FirstPersonInfoPanelComponent));
		if (m_FirstPersonPanel)
		{
			m_FirstPersonPanel.SetXRay(m_SpectatorXRay);
			m_FirstPersonPanel.SetVisible(false);
		}
		
		super.OnMenuOpen();
		InitChat();
		
		GetGame().GetCallqueue().CallLater(RoomSwitchToGlobal, 0);
	}
	
	void UpdateCursorTarget()
	{
		if (IsSpectatorSettingsOpen())
		{
			if (m_SelectedLabel)
				SetSelectedTarget(null);
			return;
		}

		int xs, ys;
		WidgetManager.GetMousePos(xs, ys);
		
		
		float xr = GetGame().GetWorkspace().DPIUnscale(xs);
		float yr = GetGame().GetWorkspace().DPIUnscale(ys);
		vector outDir;
		vector origin = GetGame().GetWorkspace().ProjScreenToWorld(xr, yr, outDir, GetGame().GetWorld());
		TraceParam trace = new TraceParam();
		trace.Start = origin;
		trace.End = origin + outDir * 1000;
		trace.Flags = TraceFlags.ANY_CONTACT | TraceFlags.WORLD | TraceFlags.ENTS | TraceFlags.OCEAN; 
		trace.LayerMask = EPhysicsLayerPresets.Projectile;
		float traceCursor = GetGame().GetWorld().TraceMove(trace, null);
		m_vSelectedPosition = trace.Start + outDir * 1000 * traceCursor;
		
		// Check icon under cursor
		array<Widget> outWidgets = {};
		array<Widget> outWidgetsOut = {};
		WidgetManager.TraceWidgets(xs, ys, GetRootWidget(), outWidgets);
		foreach (Widget widget : outWidgets)
		{
			if (!(widget.GetFlags() & WidgetFlags.IGNORE_CURSOR))
				outWidgetsOut.Insert(widget)
		}
		PS_SpectatorLabelIcon spectatorLabelIcon; 
		if (outWidgetsOut.Count() > 0)
		{
			Widget widget = outWidgetsOut[0];
			while (!spectatorLabelIcon && widget)
			{
				spectatorLabelIcon = PS_SpectatorLabelIcon.Cast(widget.FindHandler(PS_SpectatorLabelIcon));
				widget = widget.GetParent();
			}
			if (spectatorLabelIcon)
			{
				SetSelectedTarget(spectatorLabelIcon);
				return;
			}
			SetSelectedTarget(null);
			return;
		}
		// Check physic trace
		else
		{
			SCR_ChimeraCharacter character = SCR_ChimeraCharacter.Cast(trace.TraceEnt);
			if (character)
			{
				PS_SpectatorLabel spectatorLabel = PS_SpectatorLabel.Cast(character.FindComponent(PS_SpectatorLabel));
				if (spectatorLabel)
				{
					SetSelectedTarget(spectatorLabel.GetLabelIcon());
					return;
				}
			}
		}
		SetSelectedTarget(null);
	}
	
	void OpenContextClick()
	{
		if (IsSpectatorSettingsOpen())
			return;

		if (!m_SelectedLabel)
		{
			OpenContext(null);
			return;
		}
		SCR_ChimeraCharacter character = SCR_ChimeraCharacter.Cast(m_SelectedLabel.GetEntity());
		OpenContext(character);
	}
	
	// --------------------------------------------------------------------------------------------------------------------------------
	// Context menu
	void OpenContext(SCR_ChimeraCharacter character)
	{
		MenuBase menu = GetGame().GetMenuManager().GetTopMenu();
		if (!menu || menu != this)
			return;
		
		if (!character)
		{
			array<Widget> outWidgets = {};
			array<Widget> outWidgetsOut = {};
			int xs, ys;
			WidgetManager.GetMousePos(xs, ys);
			WidgetManager.TraceWidgets(xs, ys, GetRootWidget(), outWidgets);
			foreach (Widget widget : outWidgets)
			{
				if (!(widget.GetFlags() & WidgetFlags.IGNORE_CURSOR))
					outWidgetsOut.Insert(widget)
			}
			if (outWidgetsOut.Count() > 0)
				return;
			if (!PS_PlayersHelper.IsAdminOrServer())
				return;
			
			PS_ContextMenu contextMenu = PS_ContextMenu.CreateContextMenuOnMousePosition(menu.GetRootWidget(), "");
			contextMenu.ActionCreatePrefab(m_vSelectedPosition);
			contextMenu.ActionCreateAdministrator(m_vSelectedPosition);
			
			return;
		}
		
		PS_PlayableComponent playableComponent = character.PS_GetPlayable();
		if (!playableComponent)
			return;

		int playerId = PS_PlayableManager.GetInstance().GetPlayerByPlayable(playableComponent.GetRplId());

		// Locked first-person spectators may only switch the watched teammate: the lock disables the
		// free camera, so Attach/LookAt are dead actions, and the faction lock hides the other side.
		bool locked = IsFirstPersonSpectatorLocked();
		if (locked && (playerId < 1 || IsLockedSpectatorEnemyFaction(playableComponent.GetFactionKey()) || IsFirstPersonViewTargetCurrent(playerId)))
			return;

		string playerName = PS_PlayableManager.GetInstance().GetPlayerName(playerId);
		if (playerName == "")
		{
			playerName = playableComponent.GetName();
		}
		PS_ContextMenu contextMenu = PS_ContextMenu.CreateContextMenuOnMousePosition(menu.GetRootWidget(), playerName);

		if (locked)
		{
			contextMenu.ActionFirstPersonView(character).Insert(OnActionFirstPersonView);
			return;
		}

		PS_AttachManualCameraObserverComponent attachComponent = PS_AttachManualCameraObserverComponent.s_Instance;
		if (!attachComponent.GetTarget())
			contextMenu.ActionAttachTo(character).Insert(OnActionAttachTo);
		else
			contextMenu.ActionDetachFrom(character).Insert(OnActionDetachFrom);
		contextMenu.ActionLookAt(character).Insert(OnActionLookAt);
		contextMenu.ActionFirstPersonView(character).Insert(OnActionFirstPersonView);
		contextMenu.ActionRespawnInPlace(playableComponent.GetRplId(), playerId);
		if (playerId > 0)
		{
			contextMenu.ActionKick(playerId);
			contextMenu.ActionDirectMessage(playerId);
		}
	}
	void OnActionAttachTo(PS_ContextAction contextAction, PS_ContextActionDataCharacter contextActionDataCharacter)
	{
		if (IsFirstPersonSpectatorLocked())
			return;

		PS_AttachManualCameraObserverComponent attachComponent = PS_AttachManualCameraObserverComponent.s_Instance;
		if (!attachComponent)
			return;
		
		SCR_ChimeraCharacter character = contextActionDataCharacter.GetCharacter();
		attachComponent.AttachTo(character);
	}
	void OnActionDetachFrom(PS_ContextAction contextAction, PS_ContextActionDataCharacter contextActionDataCharacter)
	{
		if (IsFirstPersonSpectatorLocked())
			return;

		PS_AttachManualCameraObserverComponent attachComponent = PS_AttachManualCameraObserverComponent.s_Instance;
		if (!attachComponent)
			return;
		
		attachComponent.Detach();
	}
	void OnActionLookAt(PS_ContextAction contextAction, PS_ContextActionDataCharacter contextActionDataCharacter)
	{
		if (IsFirstPersonSpectatorLocked())
			return;

		SCR_ChimeraCharacter character = contextActionDataCharacter.GetCharacter();
		PS_SpectatorLabel spectatorLabel = PS_SpectatorLabel.Cast(character.FindComponent(PS_SpectatorLabel));
		if (!spectatorLabel)
			return;
		SetLookTarget(spectatorLabel.GetLabelIcon());
	}
	void OnActionFirstPersonView(PS_ContextAction contextAction, PS_ContextActionDataCharacter contextActionDataCharacter)
	{
		SCR_ChimeraCharacter targetCharacter = contextActionDataCharacter.GetCharacter();
		PS_PlayableComponent targetPlayable = targetCharacter.PS_GetPlayable();
		if (targetPlayable && IsLockedSpectatorEnemyFaction(targetPlayable.GetFactionKey()))
			return;

		PS_AttachManualCameraObserverComponent attachComponent = PS_AttachManualCameraObserverComponent.s_Instance;
		if (!attachComponent)
			return;

		SetLookTarget(null);
		attachComponent.Detach();

		SCR_ChimeraCharacter character = contextActionDataCharacter.GetCharacter();

		// the stream is the only first person there is. Whether the mission allows it is the server's
		// answer, and it is the answer the watcher hears, not a head lock that only looks the same.
		// Enforced like SetCameraCharacter, so the server applies the faction lock to this switch too.
		RequestFirstPersonView(character, true);
	}

	// Context menu for a playable vehicle opened from its map marker.
	void OpenVehicleContext(Vehicle vehicle)
	{
		if (!vehicle || IsSpectatorSettingsOpen())
			return;

		// Locked first-person spectators have no free camera to attach or look with.
		if (IsFirstPersonSpectatorLocked())
			return;

		MenuBase menu = GetGame().GetMenuManager().GetTopMenu();
		if (!menu || menu != this)
			return;

		string vehicleName = "";
		SCR_EditableVehicleComponent editableVehicle = SCR_EditableVehicleComponent.Cast(vehicle.FindComponent(SCR_EditableVehicleComponent));
		if (editableVehicle)
		{
			SCR_UIInfo uiInfo = editableVehicle.GetInfo();
			if (uiInfo)
				vehicleName = uiInfo.GetName();
		}

		PS_ContextMenu contextMenu = PS_ContextMenu.CreateContextMenuOnMousePosition(menu.GetRootWidget(), vehicleName);
		if (!contextMenu)
			return;

		contextMenu.ActionAttachToVehicle(vehicle).Insert(OnVehicleAttachTo);
		contextMenu.ActionLookAtVehicle(vehicle).Insert(OnVehicleLookAt);
	}

	void OnVehicleAttachTo(PS_ContextAction contextAction, PS_ContextActionDataVehicle contextActionDataVehicle)
	{
		if (IsFirstPersonSpectatorLocked())
			return;

		PS_AttachManualCameraObserverComponent attachComponent = PS_AttachManualCameraObserverComponent.s_Instance;
		if (!attachComponent)
			return;

		Vehicle vehicle = contextActionDataVehicle.GetVehicle();
		if (!vehicle)
			return;

		if (attachComponent.GetTarget() == vehicle)
			attachComponent.Detach();
		else
			attachComponent.AttachTo(vehicle);
	}

	void OnVehicleLookAt(PS_ContextAction contextAction, PS_ContextActionDataVehicle contextActionDataVehicle)
	{
		if (IsFirstPersonSpectatorLocked())
			return;

		Vehicle vehicle = contextActionDataVehicle.GetVehicle();
		if (!vehicle)
			return;

		MoveCamera(vehicle.GetOrigin());
	}

	bool RequestFirstPersonView(SCR_ChimeraCharacter character, bool enforceFactionLock = false)
	{
		if (!character)
			return false;

		if (!IsFirstPersonViewEnabled())
			return ToggleCameraLock(character);

		PS_PlayableComponent playableComponent = character.PS_GetPlayable();
		if (!playableComponent)
			return false;

		return RequestFirstPersonViewById(playableComponent.GetRplId(), enforceFactionLock);
	}

	bool IsFirstPersonViewEnabled()
	{
		return m_GameMode && m_GameMode.GetSpectatorFirstPerson();
	}

	/*
		The view a spectator had before the stream existed: pin the free camera to the target's head. It needs
		a local entity, so a target this client has not streamed is flown to first and locks on the next click.
	*/
	protected bool ToggleCameraLock(IEntity targetEntity)
	{
		CameraManager cameraManager = GetGame().GetCameraManager();
		if (!cameraManager)
			return false;

		PS_ManualCameraSpectator camera = PS_ManualCameraSpectator.Cast(cameraManager.CurrentCamera());
		if (!camera)
			return false;

		// the same target again is the way back out, which is how the stream's own toggle works too
		if (camera.IsLockActive() && camera.GetLockEntity() == targetEntity)
		{
			camera.SetLockEntity(null);
			return true;
		}

		camera.SetLockEntity(targetEntity);
		return true;
	}

	protected bool RequestCameraLockById(RplId playableId)
	{
		SCR_ChimeraCharacter target = PS_FirstPersonAccess.GetCharacterEntity(playableId);
		if (!target)
			return RequestFlyToById(playableId);

		return ToggleCameraLock(target);
	}

	/*
		By playable rather than by character: a target outside this client's replication bubble has no local
		entity to ask, and the server is the one machine that always has them.
	*/
	bool RequestFirstPersonViewById(RplId playableId, bool enforceFactionLock = false)
	{
		if (!IsFirstPersonViewEnabled())
			return RequestCameraLockById(playableId);

		PS_PlayableManager playableManager = PS_PlayableManager.GetInstance();
		if (!playableManager)
			return false;

		int targetPlayerId = playableManager.GetPlayerByPlayable(playableId);
		if (targetPlayerId < 1)
			return false;

		// the same target again is the way back out: the spectator menu itself never closes, so nothing
		// else would stop a view that is already up
		PS_FirstPersonSpectatorView view = PS_FirstPersonSpectatorView.GetInstance();
		if (view.IsActive() && view.GetTargetPlayerId() == targetPlayerId)
		{
			if (IsFirstPersonSpectatorLocked())
				return true;

			PS_FirstPersonSpectatorView.StopIfActive();
			return true;
		}

		PS_FirstPersonSpectatorComponent spectatorComp = PS_FirstPersonSpectatorComponent.GetLocal();
		if (!spectatorComp)
			return false;

		spectatorComp.RequestSpectate(targetPlayerId, enforceFactionLock);
		return true;
	}
	
	/*
		The row predates the stream and keeps its own way out: no first person means no target entity here,
		so the server - which always has them - is asked where the target stands.
	*/
	protected bool RequestFlyToById(RplId playableId)
	{
		PS_PlayableManager playableManager = PS_PlayableManager.GetInstance();
		if (!playableManager)
			return false;

		int targetPlayerId = playableManager.GetPlayerByPlayable(playableId);
		if (targetPlayerId < 1)
			return false;

		PS_FirstPersonSpectatorComponent spectatorComp = PS_FirstPersonSpectatorComponent.GetLocal();
		if (!spectatorComp)
			return false;

		spectatorComp.RequestFlyTo(targetPlayerId);
		return true;
	}

	void RoomSwitchToGlobal()
	{
		PlayerController playerController = GetGame().GetPlayerController();
		PS_PlayableControllerComponent playableController = PS_PlayableControllerComponent.Cast(playerController.FindComponent(PS_PlayableControllerComponent));
		playableController.MoveToVoNRoom(playerController.GetPlayerId(), PS_VoNRoomsManager.GetLobbyChannelKey());
	}
	
	void InitChat()
	{
		// Check if this menu has chat
		m_wChat = GetRootWidget().FindAnyWidget("ChatPanel");
		if (!m_wChat)
			return;
		
		m_ChatPanel = SCR_ChatPanel.Cast(m_wChat.FindHandler(SCR_ChatPanel));
	}
	
	override void OnMenuInit()
	{
		super.OnMenuInit();
		
		if (!m_MapEntity)
			m_MapEntity = SCR_MapEntity.GetMapInstance();
			
		m_InputManager = GetGame().GetInputManager();
		if (m_InputManager)
		{
			m_InputManager.AddActionListener("ShowScoreboard", EActionTrigger.DOWN, OnShowPlayerList);
			m_InputManager.AddActionListener("MenuOpen", EActionTrigger.DOWN, OpenPauseMenu);
			m_InputManager.AddActionListener("SpectatorToggleSettings", EActionTrigger.DOWN, Action_ToggleSpectatorSettings);
			m_InputManager.AddActionListener("SpectatorResetCamera", EActionTrigger.DOWN, ResetSpectatorSettings);
			m_InputManager.AddActionListener("ChatToggle", EActionTrigger.DOWN, ChatToggle);
			m_InputManager.AddActionListener("SwitchSpectatorUI", EActionTrigger.DOWN, Action_SwitchSpectatorUI);
			m_InputManager.AddActionListener("GadgetMap", EActionTrigger.DOWN, Action_ToggleMap);
			m_InputManager.AddActionListener("MapContextualMenu", EActionTrigger.UP, Action_MapJump);
			m_InputManager.AddActionListener("ManualCameraTeleport", EActionTrigger.DOWN, Action_ManualCameraTeleport);
			m_InputManager.AddActionListener("EditorLastNotificationTeleport", EActionTrigger.DOWN, Action_EditorLastNotificationTeleport);
			m_InputManager.AddActionListener("SpectatorToggleXRay", EActionTrigger.DOWN, Action_ToggleSpectatorXRay);
			m_InputManager.AddActionListener("SpectatorToggleDebug", EActionTrigger.DOWN, Action_ToggleFirstPersonDebug);
			m_InputManager.AddActionListener("SpectatorExitFirstPerson", EActionTrigger.DOWN, Action_StopFirstPersonView);
			m_InputManager.AddActionListener("SpectatorResetCamera", EActionTrigger.DOWN, Action_ResetCamera);
#ifdef WORKBENCH
			m_InputManager.AddActionListener("MenuOpenWB", EActionTrigger.DOWN, OpenPauseMenu);
#endif
			m_InputManager.AddActionListener("MouseLeft", EActionTrigger.UP, OpenContextClick);
		}
	}
	
	override void OnMenuClose()
	{
		// the stream, the body and the nameplate all live in this menu's overlay
		PS_FirstPersonSpectatorView.StopIfActive();
		if (m_hSpectatorSettingsDialog)
		{
			m_hSpectatorSettingsDialog.Close();
			m_hSpectatorSettingsDialog.SetSpectatorMenu(null);
		}
		if (m_hAlivePlayerListPinButton)
			m_hAlivePlayerListPinButton.m_OnToggled.Remove(OnSpectatorPinToggled);
		if (m_hVoiceChatListPinButton)
			m_hVoiceChatListPinButton.m_OnToggled.Remove(OnSpectatorPinToggled);
		if (m_hKillListPinButton)
			m_hKillListPinButton.m_OnToggled.Remove(OnSpectatorPinToggled);
		if (m_hAlivePlayerList)
			m_hAlivePlayerList.GetOnShowDead().Remove(OnShowDeadChanged);
		if (m_bNavigationSpectatorSettings)
			m_bNavigationSpectatorSettings.m_OnClicked.Remove(Action_ToggleSpectatorSettings);

		super.OnMenuClose();
		
		// Clear static self-reference so that ResetTarget() and other external
		// callers do not dereference a destroyed menu instance after close.
		ClearStatusTooltip_C(null);
		s_SpectatorMenu = null;
		SyncCameraWidgetVisibility(true);
		
		if (m_InputManager)
		{
			m_InputManager.RemoveActionListener("ShowScoreboard", EActionTrigger.DOWN, OnShowPlayerList);
			m_InputManager.RemoveActionListener("MenuOpen", EActionTrigger.DOWN, OpenPauseMenu);
			m_InputManager.RemoveActionListener("SpectatorToggleSettings", EActionTrigger.DOWN, Action_ToggleSpectatorSettings);
			m_InputManager.RemoveActionListener("SpectatorResetCamera", EActionTrigger.DOWN, ResetSpectatorSettings);
			m_InputManager.RemoveActionListener("ChatToggle", EActionTrigger.DOWN, ChatToggle);
			m_InputManager.RemoveActionListener("SwitchSpectatorUI", EActionTrigger.DOWN, Action_SwitchSpectatorUI);
			m_InputManager.RemoveActionListener("GadgetMap", EActionTrigger.DOWN, Action_ToggleMap);
			m_InputManager.RemoveActionListener("MapContextualMenu", EActionTrigger.UP, Action_MapJump);
			m_InputManager.RemoveActionListener("ManualCameraTeleport", EActionTrigger.DOWN, Action_ManualCameraTeleport);
			m_InputManager.RemoveActionListener("EditorLastNotificationTeleport", EActionTrigger.DOWN, Action_EditorLastNotificationTeleport);
			m_InputManager.RemoveActionListener("SpectatorToggleXRay", EActionTrigger.DOWN, Action_ToggleSpectatorXRay);
			m_InputManager.RemoveActionListener("SpectatorToggleDebug", EActionTrigger.DOWN, Action_ToggleFirstPersonDebug);
			m_InputManager.RemoveActionListener("SpectatorExitFirstPerson", EActionTrigger.DOWN, Action_StopFirstPersonView);
			m_InputManager.RemoveActionListener("SpectatorResetCamera", EActionTrigger.DOWN, Action_ResetCamera);
#ifdef WORKBENCH
			m_InputManager.RemoveActionListener("MenuOpenWB", EActionTrigger.DOWN, OpenPauseMenu);
#endif
			m_InputManager.RemoveActionListener("MouseLeft", EActionTrigger.UP, OpenContextClick);
		}
	}
	
	override void OnMenuUpdate(float tDelta)
	{
		super.OnMenuUpdate(tDelta);
		EnsureLockedFirstPersonTarget(tDelta);
		UpdateSpectatorCameraInput();
		
		if (m_wGameTimerText)
		{
			if (PS_SpectatorSettings.Get().ShowGameTimer)
			{
				m_wGameTimerText.SetVisible(true);
				
				PS_GameModeCoop gameModeCoop = PS_GameModeCoop.Cast(GetGame().GetGameMode());
				if (gameModeCoop)
				{
					float timeSeconds = gameModeCoop.GetElapsedTime() - gameModeCoop.GetGameStartElapsedTime();
					if (timeSeconds < 0 || gameModeCoop.GetGameStartTime() == 0)
						timeSeconds = 0;
					int seconds = Math.Mod(timeSeconds, 60);
					int minutes = (timeSeconds / 60);
					int hours = (minutes / 60);
					minutes = Math.Mod(minutes, 60);
					m_wGameTimerText.SetTextFormat("%1:%2:%3", hours.ToString(2), minutes.ToString(2), seconds.ToString(2));
				}
			}
			else
				m_wGameTimerText.SetVisible(false);
		}
		
		UpdateCursorTarget();
		SyncCameraWidgetVisibility(IsUIVisible());
		UpdateFirstPersonOverlay();
		
		if (m_ChatPanel)
			m_ChatPanel.OnUpdateChat(tDelta);
		
		if (m_MapEntity && m_MapEntity.IsOpen())
			m_InputManager.ActivateContext("MapContext");
		
		UpdateIcons();
		UpdateStatusTooltip_C();
		
		WorkspaceWidget slideWs = GetGame().GetWorkspace();
		int slideMouseX, slideMouseY;
		WidgetManager.GetMousePos(slideMouseX, slideMouseY);
		float slideCurX = slideWs.DPIUnscale(slideMouseX);
		float slideCurY = slideWs.DPIUnscale(slideMouseY);
		float slideScreenW = slideWs.DPIUnscale(slideWs.GetWidth());
		float slideCenterX = slideScreenW * 0.5;
		float slideCenterY = slideWs.DPIUnscale(slideWs.GetHeight()) * 0.5;

		// Alive player list slide (position-based hover detection to avoid hit-test flicker on list rebuild)
		if (m_wAlivePlayerList && m_wAlivePlayerList.IsVisible())
		{
			float alivePlayerListX = FrameSlot.GetPosX(m_wAlivePlayerList);
			float aliveTopY = slideCenterY - 320.0;
			bool alivePinned = m_hAlivePlayerListPinButton && m_hAlivePlayerListPinButton.IsToggled();
			bool aliveHovered = alivePinned
				|| (slideCurX >= 0 && slideCurX <= alivePlayerListX + 320.0 + 15.0
					&& slideCurY >= aliveTopY - 15.0 && slideCurY <= aliveTopY + 640.0 + 15.0);
			float targetAliveX = alivePlayerListX;
			if (aliveHovered)
			{
				targetAliveX += tDelta * 1200.0;
				if (targetAliveX > 0)
					targetAliveX = 0;
			}
			else
			{
				targetAliveX -= tDelta * 1200.0;
				if (targetAliveX < -315)
					targetAliveX = -315;
			}
			if (targetAliveX != alivePlayerListX)
				FrameSlot.SetPosX(m_wAlivePlayerList, targetAliveX);
		}
		
		// Voice chat list slide (position-based hover detection to avoid hit-test flicker on rebuild/overlap)
		if (m_wVoiceChatList && m_wVoiceChatList.IsVisible())
		{
			float voiceChatListX = FrameSlot.GetPosX(m_wVoiceChatList);
			float voiceLeftX = slideScreenW + voiceChatListX;
			float voiceTopY = slideCenterY - 320.0;
			bool voicePinned = m_hVoiceChatListPinButton && m_hVoiceChatListPinButton.IsToggled();
			bool voiceHovered = voicePinned
				|| (slideCurX >= voiceLeftX - 25.0 && slideCurX <= slideScreenW
					&& slideCurY >= voiceTopY - 25.0 && slideCurY <= voiceTopY + 640.0 + 25.0);
			float targetVoiceX = voiceChatListX;
			if (voiceHovered)
			{
				targetVoiceX -= tDelta * 1200.0;
				if (targetVoiceX < -320)
					targetVoiceX = -320;
			}
			else
			{
				targetVoiceX += tDelta * 1200.0;
				if (targetVoiceX > -5)
					targetVoiceX = -5;
			}
			if (targetVoiceX != voiceChatListX)
				FrameSlot.SetPosX(m_wVoiceChatList, targetVoiceX);
		}
		
		// Kill feed slide
		if (m_wKillListFrame && m_wKillListFrame.IsVisible())
		{
			// Kill feed lives at top-middle and slides DOWN from underneath the top SidesRatio bar (height 18).
			// Open position is Y = 18 so that it never overlaps the dynamic faction balance ratio bar.
			// Retracted position is Y = -617 (bottom at Y = 23, leaving a 5px peek below SidesRatioFrame).
			// Hover detection is POSITION-based (is the cursor inside the panel's CURRENT on-screen rect), not
			// widget-based, preventing hit-test conflicts with top-edge widgets.
			float killListY = FrameSlot.GetPosY(m_wKillListFrame);
			// Frame width is 500 and height is 640 (see KillListFrame slot); 25 = Extender hover margin.
			bool killPinned = m_hKillListPinButton && m_hKillListPinButton.IsToggled();
			bool killHovered = killPinned
				|| (slideCurX >= slideCenterX - 250 && slideCurX <= slideCenterX + 250
					&& slideCurY >= killListY - 25 && slideCurY <= killListY + 640 + 25);
			float targetKillY = killListY;
			if (killHovered)
			{
				targetKillY += tDelta * 1200.0;
				if (targetKillY > 18)
					targetKillY = 18;
			}
			else
			{
				targetKillY -= tDelta * 1200.0;
				if (targetKillY < -617)
					targetKillY = -617;
			}
			if (targetKillY != killListY)
				FrameSlot.SetPosY(m_wKillListFrame, targetKillY);
		}
		

		
		//GetGame().Getm_InputManager().ActivateContext("SpectatorContext", 1);
		
		if (m_LookTarget)
		{
			PS_ManualCameraSpectator camera = PS_ManualCameraSpectator.Cast(GetGame().GetCameraManager().CurrentCamera());
			if (camera)
			{
				vector cameraOrigin = camera.GetOrigin();
				vector characterOrigin = m_LookTarget.GetWorldPosition();
				vector rotation = characterOrigin - cameraOrigin;
				float quat[4];
				rotation.VectorToAngles().QuatFromAngles(quat);
				
				float currentQuat[4];
				vector currentMat[4];
				camera.GetTransform(currentMat);
				Math3D.MatrixToQuat(currentMat, currentQuat);
				Math3D.QuatLerp(quat, currentQuat, quat, 10*tDelta);
				
				vector mat[4];
				Math3D.QuatToMatrix(quat, mat);
				mat[3] = cameraOrigin;
				camera.SetTransform(mat);
			}
		}
	}
	
	void UpdateIcons()
	{
		PS_SpectatorLabelsManager spectatorLabelsManager = PS_SpectatorLabelsManager.GetInstance();
		if (!spectatorLabelsManager)
		{
			Print("[PS_SpecDiag] UpdateIcons: PS_SpectatorLabelsManager.GetInstance() returned null - skipping");
			return;
		}
		foreach (PS_SpectatorLabel spectatorLabel : spectatorLabelsManager.m_aSpectatorLabels)
		{
			if (!m_mIconsList.Contains(spectatorLabel))
			{
				spectatorLabel.CreateLabel(m_wIconsFrame);
				m_mIconsList.Insert(spectatorLabel, spectatorLabel);
			}
		}
		SCR_MapEntity mapEntity = SCR_MapEntity.GetMapInstance();
		Widget mapFrame = null;
		if (mapEntity && mapEntity.IsOpen())
			mapFrame = mapEntity.GetMapWidget();

		foreach (PS_SpectatorLabel spectatorLabel, PS_SpectatorLabel spectatorLabel2 : m_mIconsList)
		{
			if (!spectatorLabel)
				continue;
			spectatorLabel.UpdateLabel();
			spectatorLabel.UpdateMarker();

			PS_SpectatorLabelIconCharacter charIcon = PS_SpectatorLabelIconCharacter.Cast(spectatorLabel.GetLabelIcon());
			if (charIcon)
				charIcon.UpdateMapName(mapEntity, mapFrame);
		}

		spectatorLabelsManager.UpdateVehicleMarkers(mapEntity, false);
	}
	
	void ChatToggle()
	{
		if (IsSpectatorSettingsOpen())
			return;

		if (!m_ChatPanel)
			return;
		
		if (!m_ChatPanel.IsOpen())
			GetGame().GetCallqueue().CallLater(ChatWrap, 0);
	}
	void ChatWrap()
	{
		SCR_ChatPanelManager.GetInstance().OpenChatPanel(m_ChatPanel);
	}
	
	void OpenChat(string msg)
	{
		GetGame().GetCallqueue().CallLater(OpenChatWrap, 0, false, msg);
	}
	void OpenChatWrap(string msg)
	{
		SCR_ChatPanelManager.GetInstance().OpenChatPanel(m_ChatPanel);
		EditBoxWidget editBoxWidget = m_ChatPanel.PS_GetWidgets().m_MessageEditBox;
		editBoxWidget.SetText(msg);
	}
	

	void Action_SwitchSpectatorUI()
	{
		if (IsSpectatorSettingsOpen())
			return;

		bool visible = !m_wVoiceChatList.IsVisible();
		//m_wChat.SetVisible(visible);
		m_wVoiceChatList.SetVisible(visible);
		m_wOverlayFooter.SetVisible(visible);
		m_wEarlyAccessRoot.SetVisible(visible);
		m_wAlivePlayerList.SetVisible(visible);
		m_wKillListFrame.SetVisible(visible);
		PS_SpectatorSettings settings = PS_SpectatorSettings.Get();
		m_wIconsFrame.SetVisible(visible && settings.ShowCharacterIcons);
		UpdateSidesRatioVisibility(visible);
		if (m_wVoNOverlay) m_wVoNOverlay.SetVisible(visible && settings.ShowVoNOverlay);
		if (!visible)
			ClearStatusTooltip_C(null);
		SyncCameraWidgetVisibility(visible);
	}

	protected bool IsSpectatorSettingsOpen()
	{
		return m_hSpectatorSettingsDialog && m_hSpectatorSettingsDialog.IsOpen();
	}

	// The settings overlay is modal: while it is up, spectator input (camera, hotkeys, clicks)
	// must not leak to the HUD behind it. The dialog notifies on open/close, and OnMenuUpdate
	// re-asserts the camera state every frame so other systems re-enabling input cannot leak.
	void OnSpectatorSettingsDialogOpened()
	{
		ClearStatusTooltip_C(null);
		if (m_SelectedLabel)
			SetSelectedTarget(null);
		UpdateSpectatorCameraInput();
	}

	void OnSpectatorSettingsDialogClosed()
	{
		UpdateSpectatorCameraInput();
	}

	protected void UpdateSpectatorCameraInput()
	{
		CameraManager cameraManager = GetGame().GetCameraManager();
		if (!cameraManager)
			return;

		SCR_ManualCamera camera = SCR_ManualCamera.Cast(cameraManager.CurrentCamera());
		if (!camera)
			return;

		bool enabled = !m_bCameraInputLocked
			&& !IsSpectatorSettingsOpen()
			&& !PS_FirstPersonSpectatorView.IsSpectateActive()
			&& (!m_MapEntity || !m_MapEntity.IsOpen());
		if (camera.IsInputEnabled() != enabled)
			camera.SetInputEnabled(enabled);
	}

	protected void Action_ToggleSpectatorSettings()
	{
		if (!m_hSpectatorSettingsDialog || (m_MapEntity && m_MapEntity.IsOpen()))
			return;

		if (m_hSpectatorSettingsDialog.IsOpen())
			m_hSpectatorSettingsDialog.Close();
		else
			m_hSpectatorSettingsDialog.Open();
	}

	protected void ResetSpectatorSettings()
	{
		if (m_hSpectatorSettingsDialog && m_hSpectatorSettingsDialog.IsOpen())
			m_hSpectatorSettingsDialog.ResetToDefaults();
	}

	// The top strip (SidesRatioFrame) hosts both the sides-ratio bar and the game timer,
	// which have independent settings: hiding the ratio must not hide the timer (and vice
	// versa). The frame itself stays up while either element is shown, so no empty strip
	// is left behind when both are hidden.
	protected void UpdateSidesRatioVisibility(bool uiVisible)
	{
		PS_SpectatorSettings settings = PS_SpectatorSettings.Get();
		bool ratioVisible = settings.SidesRatioMode == 0;
		if (m_wSidesRatioFrame)
			m_wSidesRatioFrame.SetVisible(uiVisible && (ratioVisible || settings.ShowGameTimer));
		if (m_hSidesRation)
			m_hSidesRation.SetRatioVisible(uiVisible && ratioVisible);
		else if (m_wSidesRatio)
			m_wSidesRatio.SetVisible(uiVisible && ratioVisible);
	}

	void ApplySpectatorSettings()
	{
		PS_SpectatorSettings settings = PS_SpectatorSettings.Get();
		m_bApplyingSpectatorSettings = true;

		if (m_hAlivePlayerListPinButton && m_hAlivePlayerListPinButton.IsToggled() != settings.PlayerListPinned)
			m_hAlivePlayerListPinButton.SetToggled(settings.PlayerListPinned, false, false, true);
		if (m_hVoiceChatListPinButton && m_hVoiceChatListPinButton.IsToggled() != settings.VoiceChatPinned)
			m_hVoiceChatListPinButton.SetToggled(settings.VoiceChatPinned, false, false, true);
		if (m_hKillListPinButton && m_hKillListPinButton.IsToggled() != settings.KillListPinned)
			m_hKillListPinButton.SetToggled(settings.KillListPinned, false, false, true);
		if (m_hAlivePlayerList)
			m_hAlivePlayerList.SetShowDead(settings.ShowDeadPlayers);
		if (m_wIconsFrame)
			m_wIconsFrame.SetVisible(settings.ShowCharacterIcons && IsUIVisible());
		UpdateSidesRatioVisibility(IsUIVisible());
		if (m_wVoNOverlay)
			m_wVoNOverlay.SetVisible(settings.ShowVoNOverlay && IsUIVisible());
		if (!settings.ShowStatusTooltip)
			ClearStatusTooltip_C(null);
		SyncCameraWidgetVisibility(IsUIVisible());
		m_SpectatorXRay.SetEnabled(settings.ShowXRay);
		m_SpectatorXRay.SetRange(settings.XRayRange);

		m_bApplyingSpectatorSettings = false;
	}

	protected void OnSpectatorPinToggled(SCR_ButtonBaseComponent button, bool toggled)
	{
		if (m_bApplyingSpectatorSettings)
			return;

		PS_SpectatorSettings settings = PS_SpectatorSettings.Get();
		if (button == m_hAlivePlayerListPinButton)
			settings.PlayerListPinned = toggled;
		else if (button == m_hVoiceChatListPinButton)
			settings.VoiceChatPinned = toggled;
		else if (button == m_hKillListPinButton)
			settings.KillListPinned = toggled;
		else
			return;

		settings.Save();
		if (m_hSpectatorSettingsDialog)
			m_hSpectatorSettingsDialog.UpdateFromSettings();
	}

	protected void OnShowDeadChanged(bool showDead)
	{
		if (m_bApplyingSpectatorSettings)
			return;

		PS_SpectatorSettings settings = PS_SpectatorSettings.Get();
		settings.ShowDeadPlayers = showDead;
		settings.Save();
		if (m_hSpectatorSettingsDialog)
			m_hSpectatorSettingsDialog.UpdateFromSettings();
	}

	//------------------------------------------------------------------------------------------------
	//! Keeps spectator camera overlays (e.g. speed multiplier) aligned with spectator HUD visibility.
	protected void SyncCameraWidgetVisibility(bool visible)
	{
		visible = visible && PS_SpectatorSettings.Get().ShowCameraSpeed;
		CameraManager cameraManager = GetGame().GetCameraManager();
		if (!cameraManager)
			return;

		PS_ManualCameraSpectator camera = PS_ManualCameraSpectator.Cast(cameraManager.CurrentCamera());
		if (!camera)
			return;

		Widget cameraWidget = camera.GetWidget();
		if (cameraWidget && cameraWidget.IsVisible() != visible)
			cameraWidget.SetVisible(visible);
	}

	//------------------------------------------------------------------------------------------------
	//! The nameplate only means something while a stream runs; leaving the mode drops it. The outlining is shared with the free camera.
	protected void UpdateFirstPersonOverlay()
	{
		UpdateSpectatorXRay();

		PS_FirstPersonSpectatorView view = PS_FirstPersonSpectatorView.GetInstance();
		if (!view.IsActive())
		{
			if (m_FirstPersonPanel)
				m_FirstPersonPanel.SetVisible(false);

			return;
		}

		if (!m_FirstPersonPanel)
			return;

		m_FirstPersonPanel.SetVisible(IsUIVisible());
		m_FirstPersonPanel.Update();
	}

	// one toggle drives the outlining of whichever spectator camera is up: from the first person stream
	// the character under the camera is excluded, from the free camera only a lock is
	protected void UpdateSpectatorXRay()
	{
		if (PS_FirstPersonSpectatorView.IsSpectateActive())
		{
			PS_FirstPersonSpectatorView view = PS_FirstPersonSpectatorView.GetInstance();
			m_SpectatorXRay.Update(view.GetCameraPosition(), view.GetTargetCharacter());
			return;
		}

		CameraManager cameraManager = GetGame().GetCameraManager();
		if (!cameraManager)
			return;

		PS_ManualCameraSpectator camera = PS_ManualCameraSpectator.Cast(cameraManager.CurrentCamera());
		if (!camera)
			return;

		m_SpectatorXRay.Update(camera.GetOrigin(), camera.GetLockEntity());
	}

	protected void Action_ToggleSpectatorXRay()
	{
		if (IsSpectatorSettingsOpen())
			return;

		PS_SpectatorSettings settings = PS_SpectatorSettings.Get();
		settings.ShowXRay = !settings.ShowXRay;
		settings.Save();
		m_SpectatorXRay.SetEnabled(settings.ShowXRay);
		if (m_hSpectatorSettingsDialog)
			m_hSpectatorSettingsDialog.UpdateFromSettings();
	}

	protected void Action_ToggleFirstPersonDebug()
	{
		if (IsSpectatorSettingsOpen())
			return;

		if (!m_FirstPersonPanel || !PS_FirstPersonAccess.IsPrivilegedLocal())
			return;

		m_FirstPersonPanel.ToggleDebug();
	}
	
	// the spectator menu is never closed while one spectates, so leaving a view needs its own key
	protected void Action_StopFirstPersonView()
	{
		if (IsSpectatorSettingsOpen())
			return;

		if (IsFirstPersonSpectatorLocked())
			return;

		PS_FirstPersonSpectatorView.StopIfActive();

		// the fallback lives on the camera rather than in a stream, so the exit key has to release it too
		CameraManager cameraManager = GetGame().GetCameraManager();
		if (!cameraManager)
			return;

		PS_ManualCameraSpectator camera = PS_ManualCameraSpectator.Cast(cameraManager.CurrentCamera());
		if (camera)
			camera.SetLockEntity(null);
	}
	
	// Closing the map is the feedback: it has no camera indicator.
	protected void Action_MapJump()
	{
		if (IsSpectatorSettingsOpen())
			return;

		if (IsFirstPersonSpectatorLocked())
			return;

		if (!m_MapEntity || !m_MapEntity.IsOpen())
			return;

		MenuManager menuManager = GetGame().GetMenuManager();
		if (menuManager && menuManager.GetTopMenu() != this)
			return;

		// Right-click over a map marker belongs to that marker's context menu.
		if (m_MapMarkerHoveredEntity)
			return;

		JumpCameraOnMap(m_MapEntity);
		Action_ToggleMap();
	}

	protected void Action_ResetCamera()
	{
		if (m_hSpectatorSettingsDialog && m_hSpectatorSettingsDialog.IsOpen())
			return;

		if (IsFirstPersonSpectatorLocked())
			return;

		MenuManager menuManager = GetGame().GetMenuManager();
		if (menuManager && menuManager.GetTopMenu() != this)
			return;

		CameraManager cameraManager = GetGame().GetCameraManager();
		if (!cameraManager)
			return;

		PS_ManualCameraSpectator camera = PS_ManualCameraSpectator.Cast(cameraManager.CurrentCamera());
		if (!camera || camera.IsFirstPersonActive())
			return;

		camera.ResetCamera();
	}

	protected bool IsFirstPersonSpectatorLocked()
	{
		if (!m_GameMode || !m_GameMode.GetSpectatorFirstPersonLock())
		{
			LogSpectatorLockDiagnostic("inactive: game mode missing or lock disabled");
			return false;
		}

		int playerId = SCR_PlayerController.GetLocalPlayerId();
		if (SCR_Global.IsAdmin())
		{
			LogSpectatorLockDiagnostic("inactive: local player is admin");
			return false;
		}
		if (PS_FirstPersonAccess.IsGameMaster(playerId))
		{
			LogSpectatorLockDiagnostic("inactive: local player owns active Game Master editor");
			return false;
		}

		if (!m_PlayableManager)
		{
			LogSpectatorLockDiagnostic("waiting: playable manager unavailable");
			return false;
		}

		FactionKey faction = m_PlayableManager.GetSlotFactionForPlayer(playerId);
		if (faction.IsEmpty())
			faction = m_PlayableManager.GetPlayerFactionKeyRemembered(playerId);
		if (faction.IsEmpty())
		{
			LogSpectatorLockDiagnostic(string.Format("waiting: no current or remembered faction for player %1", playerId));
			return false;
		}

		PlayerManager playerManager = GetGame().GetPlayerManager();
		foreach (PS_PlayableContainer playable : m_PlayableManager.GetPlayablesSorted())
		{
			if (!playable || playable.GetDamageState() == EDamageState.DESTROYED || playable.GetFactionKey() != faction)
				continue;

			int targetPlayerId = m_PlayableManager.GetPlayerByPlayable(playable.GetRplId());
			if (targetPlayerId < 1 || targetPlayerId == playerId)
				continue;
			if (playerManager && !playerManager.IsPlayerConnected(targetPlayerId))
				continue;

			return true;
		}

		LogSpectatorLockDiagnostic(string.Format("waiting: no connected living teammate for player %1 faction=%2", playerId, faction));
		return false;
	}

	protected void LogSpectatorLockDiagnostic(string state)
	{
		if (m_sLastSpectatorLockDiagnostic == state)
			return;

		m_sLastSpectatorLockDiagnostic = state;
		PrintFormat("[PS_SpecLock] CLIENT player=%1 %2", SCR_PlayerController.GetLocalPlayerId(), state);
	}

	void OnSpectatorFirstPersonLockChanged(bool locked)
	{
		if (locked && IsFirstPersonSpectatorLocked())
		{
			PS_FirstPersonSpectatorView view = PS_FirstPersonSpectatorView.GetInstance();
			if (view.IsActive())
			{
				int localPlayerId = SCR_PlayerController.GetLocalPlayerId();
				FactionKey localFaction = m_PlayableManager.GetSlotFactionForPlayer(localPlayerId);
				if (localFaction.IsEmpty())
					localFaction = m_PlayableManager.GetPlayerFactionKeyRemembered(localPlayerId);
				FactionKey targetFaction = m_PlayableManager.GetSlotFactionForPlayer(view.GetTargetPlayerId());
				if (localFaction.IsEmpty() || targetFaction != localFaction)
					PS_FirstPersonSpectatorView.StopIfActive();
			}

			if (m_MapEntity && m_MapEntity.IsOpen())
				CloseMap();

			m_fLockedFirstPersonRetrySeconds = 0;
			EnsureLockedFirstPersonTarget(0);
			return;
		}

		if (m_bCameraInputLocked)
			SetSpectatorCameraInputLocked(false);
	}

	protected void SetSpectatorCameraInputLocked(bool locked)
	{
		m_bCameraInputLocked = locked;

		if (locked)
		{
			CameraManager cameraManager = GetGame().GetCameraManager();
			if (cameraManager)
			{
				PS_ManualCameraSpectator spectatorCamera = PS_ManualCameraSpectator.Cast(cameraManager.CurrentCamera());
				if (spectatorCamera)
					spectatorCamera.SetLockEntity(null);
			}
		}

		UpdateSpectatorCameraInput();
	}

	protected void EnsureLockedFirstPersonTarget(float timeSlice)
	{
		if (!IsFirstPersonSpectatorLocked())
		{
			m_fLockedFirstPersonRetrySeconds = 0;
			if (m_bCameraInputLocked)
				SetSpectatorCameraInputLocked(false);
			return;
		}
		if (!m_PlayableManager)
		{
			SetSpectatorCameraInputLocked(true);
			m_fLockedFirstPersonRetrySeconds = 2.0;
			LogSpectatorLockDiagnostic("waiting: cannot choose target without playable manager");
			return;
		}

		PS_FirstPersonSpectatorView view = PS_FirstPersonSpectatorView.GetInstance();
		if (view.IsActive())
		{
			m_fLockedFirstPersonRetrySeconds = 0;
			LogSpectatorLockDiagnostic(string.Format("active: watching player %1", view.GetTargetPlayerId()));
			return;
		}

		SetSpectatorCameraInputLocked(true);
		SetLookTarget(null);
		if (PS_AttachManualCameraObserverComponent.s_Instance && PS_AttachManualCameraObserverComponent.s_Instance.GetTarget())
			PS_AttachManualCameraObserverComponent.s_Instance.Detach();

		m_fLockedFirstPersonRetrySeconds -= timeSlice;
		if (m_fLockedFirstPersonRetrySeconds > 0)
			return;

		m_fLockedFirstPersonRetrySeconds = 2.0;
		int localPlayerId = SCR_PlayerController.GetLocalPlayerId();
		FactionKey localFaction = m_PlayableManager.GetSlotFactionForPlayer(localPlayerId);
		if (localFaction.IsEmpty())
			localFaction = m_PlayableManager.GetPlayerFactionKeyRemembered(localPlayerId);
		if (localFaction.IsEmpty())
			return;

		PlayerManager playerManager = GetGame().GetPlayerManager();
		array<PS_PlayableContainer> playables = m_PlayableManager.GetPlayablesSorted();
		foreach (PS_PlayableContainer playable : playables)
		{
			if (!playable || playable.GetDamageState() == EDamageState.DESTROYED)
				continue;
			if (playable.GetFactionKey() != localFaction)
				continue;

			int targetPlayerId = m_PlayableManager.GetPlayerByPlayable(playable.GetRplId());
			if (targetPlayerId < 1 || targetPlayerId == localPlayerId)
				continue;
			if (playerManager && !playerManager.IsPlayerConnected(targetPlayerId))
				continue;

			LogSpectatorLockDiagnostic(string.Format("requesting first person: player %1 -> teammate %2 playable=%3", localPlayerId, targetPlayerId, playable.GetRplId()));
			if (RequestFirstPersonViewById(playable.GetRplId()))
				return;

			LogSpectatorLockDiagnostic(string.Format("request not queued: teammate %1 playable=%2", targetPlayerId, playable.GetRplId()));
		}
	}
	
	bool IsUIVisible()
	{
		return m_wVoiceChatList.IsVisible();
	}
	
	void Action_ToggleMap()
	{
		if (IsSpectatorSettingsOpen())
			return;

		if (!m_MapEntity.IsOpen()) OpenMap();
		else CloseMap();
	}
	
	void Action_EditorLastNotificationTeleport()
	{
		if (IsSpectatorSettingsOpen())
			return;

		if (IsFirstPersonSpectatorLocked())
			return;

		if (m_vLastPingPosition != vector.Zero)
			MoveCamera(m_vLastPingPosition);
	}
	
	void Action_ManualCameraTeleport()
	{
		if (IsSpectatorSettingsOpen())
			return;

		if (IsFirstPersonSpectatorLocked())
			return;

		SCR_MapEntity mapEntity = SCR_MapEntity.GetMapInstance();
		if (mapEntity && mapEntity.IsOpen())
		{
			JumpCameraOnMap(mapEntity);
			return;
		}

		MoveCamera(GetCursorWorldPos());
	}

	protected float GetSurfaceOrWaterY(BaseWorld world, float x, float z)
	{
		float surfaceY = world.GetSurfaceY(x, z);
		float waterY = world.GetOceanBaseHeight();
		if (surfaceY < waterY)
			return waterY;

		return surfaceY;
	}

	protected void JumpCameraOnMap(SCR_MapEntity mapEntity)
	{
		ArmaReforgerScripted game = GetGame();
		BaseWorld world = game.GetWorld();
		CameraManager cameraManager = game.GetCameraManager();
		if (!world || !cameraManager)
			return;

		float worldX, worldY;
		mapEntity.GetMapCursorWorldPosition(worldX, worldY);

		vector worldMin, worldMax;
		world.GetBoundBox(worldMin, worldMax);
		if (worldX < worldMin[0] || worldX > worldMax[0] || worldY < worldMin[2] || worldY > worldMax[2])
			return;

		PS_ManualCameraSpectator specCam = PS_ManualCameraSpectator.Cast(cameraManager.CurrentCamera());
		if (!specCam)
			return;

		vector camMat[4];
		specCam.GetTransform(camMat);

		float curSurfaceY = GetSurfaceOrWaterY(world, camMat[3][0], camMat[3][2]);
		float heightAboveSurface = camMat[3][1] - curSurfaceY;
		if (heightAboveSurface < 30.0)
			heightAboveSurface = 30.0;

		float destSurfaceY = GetSurfaceOrWaterY(world, worldX, worldY);
		camMat[3] = Vector(worldX, destSurfaceY + heightAboveSurface, worldY);

		specCam.SetLockEntity(null);
		specCam.Detach();
		specCam.SetTransform(camMat);
	}
	
	void MoveCamera(vector worldPosition)
	{
		SCR_ManualCamera camera = SCR_ManualCamera.Cast(GetGame().GetCameraManager().CurrentCamera());
		if (camera)
		{
			SCR_TeleportToCursorManualCameraComponent teleportComponent = SCR_TeleportToCursorManualCameraComponent.Cast(camera.FindCameraComponent(SCR_TeleportToCursorManualCameraComponent));
			if (teleportComponent)
			{
				teleportComponent.TeleportCamera(worldPosition, true, false);
			}
		}
	}
	
	vector GetCursorWorldPos()
	{
		ArmaReforgerScripted game = GetGame();
		WorkspaceWidget workspace = game.GetWorkspace();
		BaseWorld world = game.GetWorld();
		
		vector worldPos = "0 0 0";
		
		// If map is open return map cursor world position
		SCR_MapEntity mapEntity = SCR_MapEntity.GetMapInstance();
		if (mapEntity && mapEntity.IsOpen())
		{
			float worldX, worldY;
			mapEntity.GetMapCursorWorldPosition(worldX, worldY);
			worldPos[0] = worldX;
			worldPos[2] = worldY;
			worldPos[1] = world.GetSurfaceY(worldPos[0], worldPos[2]);
			
			return worldPos;
		}
		
		
		vector cursorPos = GetCursorPos();
		vector outDir;
		vector startPos = workspace.ProjScreenToWorld(cursorPos[0], cursorPos[1], outDir, world, -1);
		outDir *= 1000.0;
	
		autoptr TraceParam trace = new TraceParam();
		trace.Start = startPos;
		trace.End = startPos + outDir;
		trace.Flags = TraceFlags.ANY_CONTACT | TraceFlags.WORLD | TraceFlags.ENTS | TraceFlags.OCEAN;
		trace.LayerMask = EPhysicsLayerPresets.Projectile;
		
		float traceDis = world.TraceMove(trace, null);
		worldPos = startPos + outDir * traceDis;
		
		return worldPos;
	}
	
	vector GetCursorPos()
	{
		int cursorX, cursorY;
		if (m_InputManager && m_InputManager.IsUsingMouseAndKeyboard())
		{
			WidgetManager.GetMousePos(cursorX, cursorY);
			return Vector(GetGame().GetWorkspace().DPIUnscale(cursorX), GetGame().GetWorkspace().DPIUnscale(cursorY), 0);
		} else {
			return Vector(GetGame().GetWorkspace().DPIUnscale(GetGame().GetWorkspace().GetWidth()/2.0), GetGame().GetWorkspace().DPIUnscale(GetGame().GetWorkspace().GetHeight()/2.0), 0);
		}
	}
	
	void OpenMap()
	{
		OpenMapInternal();
	}

	// A running first person stream keeps running under the map: closing the map returns to the same
	// view, and the watched player may themselves be looking at their map, mirrored by the calls below.
	protected void OpenMapInternal()
	{
		ClearStatusTooltip_C(null);
		SCR_ManualCamera camera = SCR_ManualCamera.Cast(GetGame().GetCameraManager().CurrentCamera());
		if (camera)
			camera.SetInputEnabled(false);
		
		m_wMapFrame.SetVisible(true);
		
		// WUT?
		SCR_WidgetHelper.RemoveAllChildren(m_wMapFrame.FindAnyWidget("ToolMenuHoriz"));
		
		BaseGameMode gameMode = GetGame().GetGameMode();
		if (!gameMode)
			return;
		
		SCR_MapConfigComponent configComp = SCR_MapConfigComponent.Cast(gameMode.FindComponent(SCR_MapConfigComponent));
		if (!configComp)
			return;
		
		MapConfiguration mapConfigFullscreen = m_MapEntity.SetupMapConfig(EMapEntityMode.FULLSCREEN, configComp.GetEditorMapConfig(), m_wMapFrame); // MAP MADED BY RETARD, so reload it twice
		mapConfigFullscreen.MapEntityMode = EMapEntityMode.PLAIN;
		m_MapEntity.OpenMap(mapConfigFullscreen);
		m_MapEntity.CloseMap();
		mapConfigFullscreen.MapEntityMode = EMapEntityMode.FULLSCREEN;
		m_MapEntity.OpenMap(mapConfigFullscreen);
	}
	
	void CloseMap()
	{
		m_bMapOpenedByMirror = false;
		m_wMapFrame.SetVisible(false);

		m_MapEntity.CloseMap();
		UpdateSpectatorCameraInput();
	}

	// The lock guards the manual map key, not the mirror: the watcher sees exactly what the target
	// sees, their map included. Closing by hand clears the mirror claim in CloseMap.
	void OnWatchedTargetMapOpened()
	{
		if (IsSpectatorSettingsOpen() || !m_MapEntity || m_MapEntity.IsOpen())
			return;

		MenuManager menuManager = GetGame().GetMenuManager();
		if (!menuManager || menuManager.GetTopMenu() != this)
			return;

		m_bMapOpenedByMirror = true;
		OpenMapInternal();
	}

	void OnWatchedTargetMapClosed()
	{
		if (!m_bMapOpenedByMirror)
			return;

		m_bMapOpenedByMirror = false;
		if (m_MapEntity && m_MapEntity.IsOpen())
			CloseMap();
	}

	//------------------------------------------------------------------------------------------------
	void ShowStatusTooltip_C(PS_SpectatorLabelIconCharacter owner)
	{
		if (!owner || !m_wStatusTooltip)
			return;

		if (!IsUIVisible() || !PS_SpectatorSettings.Get().ShowStatusTooltip || IsSpectatorSettingsOpen() || (m_MapEntity && m_MapEntity.IsOpen()))
		{
			ClearStatusTooltip_C(null);
			return;
		}

		if (!owner.IsStatusTooltipEligible_C())
		{
			ClearStatusTooltip_C(owner);
			return;
		}

		if (m_StatusTooltipOwner != owner)
		{
			m_aLastActiveDamageTypes.Clear();
			m_iLastConditionMode = -1;
			m_bLastTooltipUnconscious = false;
			ClearStatusConditionIcons_C();
			m_StatusTooltipOwner = owner;
		}

		UpdateStatusTooltip_C();
	}

	//------------------------------------------------------------------------------------------------
	//! Clears the status card only when owner is null or matches the active hover owner.
	void ClearStatusTooltip_C(PS_SpectatorLabelIconCharacter owner)
	{
		if (owner && m_StatusTooltipOwner != owner)
			return;

		m_StatusTooltipOwner = null;
		m_aLastActiveDamageTypes.Clear();
		m_iLastConditionMode = -1;
		m_bLastTooltipUnconscious = false;
		ClearStatusConditionIcons_C();

		if (m_wStatusTooltip)
			m_wStatusTooltip.SetVisible(false);
	}

	//------------------------------------------------------------------------------------------------
	protected void ClearStatusConditionIcons_C()
	{
		if (!m_wStatusConditionsIcons)
			return;

		SCR_WidgetHelper.RemoveAllChildren(m_wStatusConditionsIcons);
	}

	//------------------------------------------------------------------------------------------------
	protected void AddStatusConditionIcon_C(SCR_DamageStateUIInfo uiInfo)
	{
		if (!m_wStatusConditionsIcons || !uiInfo)
			return;

		WorkspaceWidget ws = GetGame().GetWorkspace();
		if (!ws)
			return;

		Widget iconWidget = ws.CreateWidgets(DAMAGE_STATE_ICON_LAYOUT, m_wStatusConditionsIcons);
		if (!iconWidget)
			return;

		iconWidget.SetFlags(WidgetFlags.IGNORE_CURSOR);
		SCR_DamageStateUIComponent stateUI = SCR_DamageStateUIComponent.Cast(iconWidget.FindHandler(SCR_DamageStateUIComponent));
		if (!stateUI)
		{
			iconWidget.RemoveFromHierarchy();
			return;
		}

		stateUI.SetSize(STATUS_CONDITION_ICON_SIZE);
		stateUI.SetVisuals(uiInfo);
	}

	//------------------------------------------------------------------------------------------------
	protected void UpdateStatusTooltip_C()
	{
		if (!m_StatusTooltipOwner || !m_wStatusTooltip)
			return;

		if (!IsUIVisible() || (m_MapEntity && m_MapEntity.IsOpen()) || !m_StatusTooltipOwner.IsStatusTooltipEligible_C())
		{
			ClearStatusTooltip_C(null);
			return;
		}

		SCR_ChimeraCharacter character = m_StatusTooltipOwner.GetCharacter_C();
		if (!character)
		{
			ClearStatusTooltip_C(null);
			return;
		}

		vector iconScreenPos;
		if (!m_StatusTooltipOwner.GetScreenPosition_C(iconScreenPos))
		{
			ClearStatusTooltip_C(null);
			return;
		}

		if (m_wStatusPlayerName)
			m_wStatusPlayerName.SetText(m_StatusTooltipOwner.GetStatusPlayerName_C());

		DamageManagerComponent damageManager = DamageManagerComponent.Cast(character.FindComponent(DamageManagerComponent));
		SCR_CharacterDamageManagerComponent charDamageManager = SCR_CharacterDamageManagerComponent.Cast(damageManager);
		SCR_CharacterControllerComponent controller = m_StatusTooltipOwner.GetControllerComponent_C();
		bool isDead = damageManager && damageManager.GetState() == EDamageState.DESTROYED;

		bool showHealth = damageManager && damageManager.IsDamageHandlingEnabled() && !isDead;
		if (m_wStatusHealthRow)
			m_wStatusHealthRow.SetVisible(showHealth);
		if (showHealth)
		{
			float health = Math.Clamp(damageManager.GetHealthScaled(), 0.0, 1.0);
			SetStatusBarValue_C(m_wStatusHealthFill, m_wStatusHealthEmpty, health);
			if (m_wStatusHealthValue)
				m_wStatusHealthValue.SetText(string.Format("%1%%", Math.Round(health * 100)));
		}

		HitZone bloodHitZone;
		if (charDamageManager)
			bloodHitZone = charDamageManager.GetBloodHitZone();
		bool showBlood = bloodHitZone && !isDead;
		if (m_wStatusBloodRow)
			m_wStatusBloodRow.SetVisible(showBlood);
		if (showBlood)
		{
			float bloodLevel = Math.InverseLerp(bloodHitZone.GetDamageStateThreshold(ECharacterBloodState.DESTROYED), 1.0, bloodHitZone.GetHealthScaled());
			bloodLevel = Math.Clamp(bloodLevel, 0.0, 1.0);
			SetStatusBarValue_C(m_wStatusBloodFill, m_wStatusBloodEmpty, bloodLevel);
			if (m_wStatusBloodFill)
			{
				bool isBleeding = charDamageManager && charDamageManager.IsBleeding();
				if (isBleeding)
					m_wStatusBloodFill.SetColor(Color.FromRGBA(217, 56, 46, 255));
				else
					m_wStatusBloodFill.SetColor(Color.FromRGBA(226, 167, 65, 255));
			}
			if (m_wStatusBloodValue)
				m_wStatusBloodValue.SetText(string.Format("%1%%", Math.Round(bloodLevel * 100)));
		}

		UpdateStatusConditions_C(damageManager, charDamageManager, controller, isDead);

		m_wStatusTooltip.SetVisible(true);
		PositionStatusTooltip_C(iconScreenPos);
	}

	//------------------------------------------------------------------------------------------------
	protected void SetStatusBarValue_C(Widget fillWidget, Widget emptyWidget, float value)
	{
		float clamped = Math.Clamp(value, 0.0, 1.0);
		if (fillWidget)
		{
			bool showFill = clamped > 0.001;
			fillWidget.SetVisible(showFill);
			if (showFill)
				LayoutSlot.SetFillWeight(fillWidget, clamped);
		}
		if (emptyWidget)
		{
			bool showEmpty = clamped < 0.999;
			emptyWidget.SetVisible(showEmpty);
			if (showEmpty)
				LayoutSlot.SetFillWeight(emptyWidget, 1.0 - clamped);
		}
	}

	//------------------------------------------------------------------------------------------------
	protected void UpdateStatusConditions_C(DamageManagerComponent damageManager, SCR_CharacterDamageManagerComponent charDamageManager, SCR_CharacterControllerComponent controller, bool isDead)
	{
		if (!m_wStatusConditionsRow)
			return;

		if (isDead)
		{
			string deadLabel = "#PS_SpectatorStatus_Dead";
			SCR_DamageStateUIInfo deathUiInfo;
			if (m_DamageStateConfig)
			{
				deathUiInfo = m_DamageStateConfig.GetDeathStateUiInfo();
				if (deathUiInfo && !deathUiInfo.GetName().IsEmpty())
					deadLabel = deathUiInfo.GetName();
			}

			if (m_iLastConditionMode != 2)
			{
				m_iLastConditionMode = 2;
				m_bLastTooltipUnconscious = false;
				m_aLastActiveDamageTypes.Clear();
				ClearStatusConditionIcons_C();
				AddStatusConditionIcon_C(deathUiInfo);
			}

			if (m_wStatusConditionsText)
				m_wStatusConditionsText.SetText(WidgetManager.Translate(deadLabel));
			m_wStatusConditionsRow.SetVisible(true);
			return;
		}

		bool isUnconscious = controller && controller.GetLifeState() == ECharacterLifeState.INCAPACITATED;
		array<EDamageType> activeTypes = {};
		array<string> conditionLabels = {};

		if (isUnconscious)
		{
			string unconLabel = "#PS_SpectatorStatus_Unconscious";
			if (m_DamageStateConfig && m_DamageStateConfig.GetUnconciousStateUiInfo() && !m_DamageStateConfig.GetUnconciousStateUiInfo().GetName().IsEmpty())
				unconLabel = m_DamageStateConfig.GetUnconciousStateUiInfo().GetName();
			conditionLabels.Insert(WidgetManager.Translate(unconLabel));
		}

		if (damageManager)
		{
			if (!m_aDamageStateUiInfo.IsEmpty())
			{
				foreach (SCR_DamageStateInfo damageStateInfo : m_aDamageStateUiInfo)
				{
					bool isDps = false;
					if (damageStateInfo.m_eDamageType != EDamageType.BLEEDING)
						isDps = damageManager.IsDamagedOverTime(damageStateInfo.m_eDamageType);
					else
						isDps = charDamageManager && charDamageManager.IsBleeding();

					if (!isDps)
						continue;

					activeTypes.Insert(damageStateInfo.m_eDamageType);
					if (damageStateInfo.m_UiInfo && !damageStateInfo.m_UiInfo.GetName().IsEmpty())
						conditionLabels.Insert(WidgetManager.Translate(damageStateInfo.m_UiInfo.GetName()));
					else if (damageStateInfo.m_eDamageType == EDamageType.BLEEDING)
						conditionLabels.Insert(WidgetManager.Translate("#PS_SpectatorStatus_Bleeding"));
					else
						conditionLabels.Insert(typename.EnumToString(EDamageType, damageStateInfo.m_eDamageType));
				}
			}
			else if (charDamageManager && charDamageManager.IsBleeding())
			{
				activeTypes.Insert(EDamageType.BLEEDING);
				conditionLabels.Insert(WidgetManager.Translate("#PS_SpectatorStatus_Bleeding"));
			}
		}

		if (!isUnconscious && activeTypes.IsEmpty())
		{
			if (m_iLastConditionMode != 0)
			{
				m_iLastConditionMode = 0;
				m_bLastTooltipUnconscious = false;
				m_aLastActiveDamageTypes.Clear();
				ClearStatusConditionIcons_C();
			}
			m_wStatusConditionsRow.SetVisible(false);
			return;
		}

		bool changed = (m_iLastConditionMode != 1) || (m_bLastTooltipUnconscious != isUnconscious) || (activeTypes.Count() != m_aLastActiveDamageTypes.Count());
		if (!changed)
		{
			for (int i = 0; i < activeTypes.Count(); i++)
			{
				if (activeTypes[i] != m_aLastActiveDamageTypes[i])
				{
					changed = true;
					break;
				}
			}
		}

		if (changed)
		{
			ClearStatusConditionIcons_C();
			if (m_DamageStateConfig)
			{
				if (isUnconscious)
					AddStatusConditionIcon_C(m_DamageStateConfig.GetUnconciousStateUiInfo());
				foreach (EDamageType dmgType : activeTypes)
					AddStatusConditionIcon_C(m_DamageStateConfig.GetUiInfo(dmgType));
			}
			m_iLastConditionMode = 1;
			m_bLastTooltipUnconscious = isUnconscious;
			m_aLastActiveDamageTypes.Copy(activeTypes);
		}

		if (m_wStatusConditionsText)
		{
			string joined;
			for (int i = 0; i < conditionLabels.Count(); i++)
			{
				if (i > 0)
					joined += ", ";
				joined += conditionLabels[i];
			}
			m_wStatusConditionsText.SetText(joined);
		}
		m_wStatusConditionsRow.SetVisible(true);
	}

	//------------------------------------------------------------------------------------------------
	protected void PositionStatusTooltip_C(vector iconScreenPos)
	{
		WorkspaceWidget ws = GetGame().GetWorkspace();
		if (!ws || !m_wStatusTooltip)
			return;

		float rawW, rawH;
		m_wStatusTooltip.GetScreenSize(rawW, rawH);
		float cardW = ws.DPIUnscale(rawW);
		float cardH = ws.DPIUnscale(rawH);
		if (cardW <= 0)
			cardW = 230.0;
		if (cardH <= 0)
			cardH = 110.0;

		float screenW = ws.DPIUnscale(ws.GetWidth());
		float screenH = ws.DPIUnscale(ws.GetHeight());
		float margin = 8.0;

		float posX = iconScreenPos[0] + STATUS_TOOLTIP_OFFSET_X;
		if (posX + cardW > screenW - margin)
			posX = iconScreenPos[0] - cardW - STATUS_TOOLTIP_OFFSET_X;
		posX = Math.Clamp(posX, margin, Math.Max(margin, screenW - cardW - margin));

		float posY = iconScreenPos[1] + STATUS_TOOLTIP_OFFSET_Y;
		if (posY + cardH > screenH - margin)
			posY = iconScreenPos[1] - cardH - STATUS_TOOLTIP_OFFSET_Y;
		posY = Math.Clamp(posY, margin, Math.Max(margin, screenH - cardH - margin));

		FrameSlot.SetPos(m_wStatusTooltip, posX, posY);
	}
}
