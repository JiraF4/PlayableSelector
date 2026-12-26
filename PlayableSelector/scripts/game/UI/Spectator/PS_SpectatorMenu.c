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
	protected static const ResourceName VEHICLE_WRAPPER_IMAGESET = "{3262679C50EF4F01}UI/Textures/Icons/icons_wrapperUI.imageset";
	protected static const ResourceName MEDICAL_ICONS_IMAGESET = "{B9199157B90D6216}UI/Textures/InventoryIcons/Medical/Medical-icons.imageset";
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
	SCR_InputButtonComponent m_bNavigationResetCamera;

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
	protected Widget m_wStatusHeaderIconWrap;
	protected ImageWidget m_wStatusHeaderIconBg;
	protected ImageWidget m_wStatusHeaderIconCircle;
	protected ImageWidget m_wStatusHeaderIcon;
	protected RichTextWidget m_wStatusPlayerName;
	protected RichTextWidget m_wStatusCallsign;
	protected string m_sLastCallsignText;
	protected Widget m_wStatusHealthRow;
	protected TextWidget m_wStatusHealthValue;
	protected Widget m_wStatusHealthFill;
	protected Widget m_wStatusHealthEmpty;
	protected int m_iLastHealthPercent = -1;
	protected Widget m_wStatusBloodRow;
	protected TextWidget m_wStatusBloodValue;
	protected Widget m_wStatusBloodFill;
	protected Widget m_wStatusBloodEmpty;
	protected int m_iLastBloodPercent = -1;
	protected Widget m_wStatusConditionsRow;
	protected Widget m_wStatusConditionsIcons;
	protected TextWidget m_wStatusConditionsText;
	protected Widget m_wStatusBodyPartsRow;
	protected RichTextWidget m_wStatusBodyPartsValue;
	protected PS_SpectatorLabelIconCharacter m_StatusTooltipOwner;
	protected ref array<ref SCR_DamageStateInfo> m_aDamageStateUiInfo = {};
	protected ref array<EDamageType> m_aLastActiveDamageTypes = {};
	protected int m_iLastConditionMode = -1;
	protected bool m_bLastTooltipUnconscious = false;
	protected bool m_bLastTooltipFractured = false;
	protected string m_sLastStatusBodyPartsText;
	protected int m_iLastStatusBodyPartsVisible = -1;
	protected Widget m_wStatusFactionRow;
	protected TextWidget m_wStatusFactionValue;
	protected Widget m_wStatusWeaponsRow;
	protected TextWidget m_wStatusWeaponsValue;
	protected Widget m_wStatusAIStateRow;
	protected TextWidget m_wStatusAIStateValue;
	protected Widget m_wStatusIdentityNameRow;
	protected TextWidget m_wStatusIdentityNameValue;
	protected Widget m_wStatusBloodTypeRow;
	protected TextWidget m_wStatusBloodTypeValue;
	protected Widget m_wStatusBornRow;
	protected TextWidget m_wStatusBornValue;
	protected Widget m_wStatusBioBlock;
	protected TextWidget m_wStatusBioValue;
	protected Widget m_wStatusIdentityDividerWrap;
	protected Widget m_wStatusKillerRow;
	protected TextWidget m_wStatusKillerValue;
	protected Widget m_wStatusKillWeaponRow;
	protected TextWidget m_wStatusKillWeaponValue;
	protected Widget m_wStatusKillAmmoRow;
	protected TextWidget m_wStatusKillAmmoValue;
	protected Widget m_wStatusKillDistanceRow;
	protected TextWidget m_wStatusKillDistanceValue;
	protected Widget m_wStatusKillHitZoneRow;
	protected TextWidget m_wStatusKillHitZoneValue;
	protected bool m_bStatusDetailsFilled = false;
	protected bool m_bLastTooltipDead = false;
	protected int m_iLastStatusTooltipMode = -1;
	protected int m_iLastKillHistoryCount = -1;
	protected string m_sLastAIStateText;
	protected string m_sLastStatusPlayerName;
	protected PS_SpectatorLabelIconCharacter m_LastStatusHeaderOwner;
	protected SCR_Faction m_LastStatusHeaderFaction;
	protected int m_iLastStatusHeaderDead = -1;
	protected int m_iLastBloodBleeding = -1;
	protected string m_sLastStatusConditionsText;
	protected float m_fLastStatusTooltipX;
	protected float m_fLastStatusTooltipY;
	protected bool m_bHasStatusTooltipPos;

	// Vehicle hover card + 3D vehicle label icons (client-only).
	protected Widget m_wVehicleTooltip;
	protected Widget m_wVehicleHeaderIconWrap;
	protected ImageWidget m_wVehicleHeaderIconBg;
	protected ImageWidget m_wVehicleHeaderIconCircle;
	protected ImageWidget m_wVehicleHeaderIcon;
	protected RichTextWidget m_wVehicleName;
	protected Widget m_wVehicleArmorRow;
	protected TextWidget m_wVehicleArmorValue;
	protected Widget m_wVehicleArmorFill;
	protected Widget m_wVehicleArmorEmpty;
	protected Widget m_wVehicleFuelRow;
	protected TextWidget m_wVehicleFuelValue;
	protected Widget m_wVehicleFuelFill;
	protected Widget m_wVehicleFuelEmpty;
	protected Widget m_wVehiclePartsRow;
	protected Widget m_wVehiclePartEngineWrap;
	protected ImageWidget m_wVehiclePartEngine;
	protected Widget m_wVehiclePartGearboxWrap;
	protected ImageWidget m_wVehiclePartGearbox;
	protected Widget m_wVehiclePartWheelsWrap;
	protected ImageWidget m_wVehiclePartWheels;
	protected Widget m_wVehiclePartFuelWrap;
	protected ImageWidget m_wVehiclePartFuel;
	protected Widget m_wVehiclePartRotorMainWrap;
	protected ImageWidget m_wVehiclePartRotorMain;
	protected Widget m_wVehiclePartRotorRearWrap;
	protected ImageWidget m_wVehiclePartRotorRear;
	protected Widget m_wVehiclePartFireWrap;
	protected ImageWidget m_wVehiclePartFire;
	protected Widget m_wVehicleSuppliesRow;
	protected TextWidget m_wVehicleSuppliesValue;
	protected Widget m_wVehicleDriverRow;
	protected TextWidget m_wVehicleDriverValue;
	protected Widget m_wVehicleGunnersRow;
	protected TextWidget m_wVehicleGunnersValue;
	protected Widget m_wVehiclePassengersRow;
	protected TextWidget m_wVehiclePassengersValue;
	protected PS_SpectatorLabelIconVehicle m_VehicleTooltipOwner;
	protected ref map<RplId, PS_SpectatorLabelIconVehicle> m_mVehicleIcons = new map<RplId, PS_SpectatorLabelIconVehicle>();
	protected float m_fVehicleIconSyncTime;
	protected static const ResourceName VEHICLE_ICON_LAYOUT = "{9FD9111D53704027}UI/Spectator/SpectatorLabelIconVehicle.layout";

	protected static const float CURSOR_TRACE_PERIOD_MS = 100.0;
	protected float m_fLastCursorTraceTime = -1000.0;
	protected int m_iLastCursorTraceMouseX = -1;
	protected int m_iLastCursorTraceMouseY = -1;
	protected vector m_vLastCursorTraceCamPos;

	protected int m_iLastIconsFrameVisible = -1;
	protected bool m_bCharacterIconsHiddenBySetting;
	protected bool m_bVehicleIconsHiddenBySetting;

	protected static const float VEHICLE_TOOLTIP_UPDATE_MS = 150.0;
	protected float m_fLastVehicleTooltipUpdateTime = -1000.0;
	protected string m_sLastVehicleTooltipName;
	protected PS_SpectatorLabelIconVehicle m_LastVehicleHeaderOwner;
	protected SCR_Faction m_LastVehicleHeaderFaction;
	protected int m_iLastVehicleHeaderDestroyed = -1;
	protected int m_iLastVehicleArmorPercent = -2;
	protected int m_iLastVehicleFuelPercent = -2;
	protected int m_iLastVehiclePartsVisible = -1;
	protected int m_iLastVehiclePartEngine = -1;
	protected int m_iLastVehiclePartGearbox = -1;
	protected int m_iLastVehiclePartWheels = -1;
	protected int m_iLastVehiclePartFuel = -1;
	protected int m_iLastVehiclePartRotorMain = -1;
	protected int m_iLastVehiclePartRotorRear = -1;
	protected int m_iLastVehiclePartFire = -1;
	protected int m_iLastVehicleGearboxHeli = -1;
	protected string m_sLastVehicleSuppliesText;
	protected int m_iLastVehicleSuppliesVisible = -1;
	protected string m_sLastVehicleDriverText;
	protected int m_iLastVehicleDriverVisible = -1;
	protected string m_sLastVehicleGunnersText;
	protected int m_iLastVehicleGunnersVisible = -1;
	protected int m_iLastVehiclePassOccupied = -1;
	protected int m_iLastVehiclePassTotal = -1;
	protected int m_iLastVehiclePassVisible = -1;
	protected int m_iLastVehicleTooltipMode = -1;
	protected float m_fLastVehicleTooltipX;
	protected float m_fLastVehicleTooltipY;
	protected bool m_bHasVehicleTooltipPos;
	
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
		if (m_SelectedLabel == target)
			return;

		if (m_SelectedLabel)
			m_SelectedLabel.SetSelected(false);
		m_SelectedLabel = target;
		if (m_SelectedLabel)
			m_SelectedLabel.SetSelected(true);

		PS_SpectatorLabelIconCharacter charIcon = PS_SpectatorLabelIconCharacter.Cast(m_SelectedLabel);
		if (charIcon)
		{
			ClearVehicleTooltip_C(null);
			if (charIcon.IsStatusTooltipEligible_C())
				ShowStatusTooltip_C(charIcon);
			else
				ClearStatusTooltip_C(null);
			return;
		}

		PS_SpectatorLabelIconVehicle vehIcon = PS_SpectatorLabelIconVehicle.Cast(m_SelectedLabel);
		if (vehIcon)
		{
			ClearStatusTooltip_C(null);
			if (vehIcon.IsStatusTooltipEligible_C())
				ShowVehicleTooltip_C(vehIcon);
			else
				ClearVehicleTooltip_C(null);
			return;
		}

		ClearStatusTooltip_C(null);
		ClearVehicleTooltip_C(null);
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

	//! True when m_SpectatorFactionLock restricts this non-privileged spectator from flying to an enemy target.
	bool IsSpectatorEnemyFactionBlocked_C(FactionKey targetFaction)
	{
		if (!m_GameMode || !m_GameMode.GetSpectatorFactionLock() || !m_PlayableManager)
			return false;

		if (PS_FirstPersonAccess.IsPrivilegedLocal())
			return false;

		int playerId = SCR_PlayerController.GetLocalPlayerId();
		FactionKey watcherFaction = m_PlayableManager.GetSlotFactionForPlayer(playerId);
		if (watcherFaction.IsEmpty())
			watcherFaction = m_PlayableManager.GetPlayerFactionKeyRemembered(playerId);
		if (watcherFaction.IsEmpty())
			return false;

		return targetFaction != watcherFaction;
	}

	//! Stops any active first-person stream and moves the free spectator camera behind the playable entity (or corpse).
	bool FlyCameraToPlayable_C(RplId playableId)
	{
		if (playableId == RplId.Invalid())
			return false;

		if (m_PlayableManager)
		{
			PS_PlayableContainer playable = m_PlayableManager.GetPlayableById(playableId);
			if (playable && IsSpectatorEnemyFactionBlocked_C(playable.GetFactionKey()))
				return false;
		}

		if (PS_FirstPersonSpectatorView.IsSpectateActive())
			PS_FirstPersonSpectatorView.StopIfActive();

		SetLookTarget(null);
		if (PS_AttachManualCameraObserverComponent.s_Instance && PS_AttachManualCameraObserverComponent.s_Instance.GetTarget())
			PS_AttachManualCameraObserverComponent.s_Instance.Detach();

		CameraManager cameraManager = GetGame().GetCameraManager();
		PS_ManualCameraSpectator camera;
		if (cameraManager)
			camera = PS_ManualCameraSpectator.Cast(cameraManager.CurrentCamera());

		if (camera)
			camera.SetLockEntity(null);

		IEntity targetEntity;
		RplComponent rplComp = RplComponent.Cast(Replication.FindItem(playableId));
		if (rplComp)
			targetEntity = rplComp.GetEntity();

		if (targetEntity && camera)
		{
			vector transform[4];
			targetEntity.GetWorldTransform(transform);
			camera.SetCameraBehindPosition(transform[3], transform[2]);
			return true;
		}

		PS_FirstPersonSpectatorComponent spectatorComp = PS_FirstPersonSpectatorComponent.GetLocal();
		if (!spectatorComp)
			return false;

		spectatorComp.RequestFlyToPlayable(playableId);
		return true;
	}

	//! Checks whether a kill feed card click is allowed under current lock rules and moves the free camera via server RPC.
	bool FlyCameraToKillEntry_C(int killIndex, bool flyToKiller, FactionKey targetFaction)
	{
		if (killIndex < 0)
			return false;

		if (IsFirstPersonSpectatorLocked())
			return false;

		if (!targetFaction.IsEmpty() && targetFaction != "-" && IsSpectatorEnemyFactionBlocked_C(targetFaction))
			return false;

		if (PS_FirstPersonSpectatorView.IsSpectateActive())
			PS_FirstPersonSpectatorView.StopIfActive();

		SetLookTarget(null);
		if (PS_AttachManualCameraObserverComponent.s_Instance && PS_AttachManualCameraObserverComponent.s_Instance.GetTarget())
			PS_AttachManualCameraObserverComponent.s_Instance.Detach();

		CameraManager cameraManager = GetGame().GetCameraManager();
		if (cameraManager)
		{
			PS_ManualCameraSpectator camera = PS_ManualCameraSpectator.Cast(cameraManager.CurrentCamera());
			if (camera)
				camera.SetLockEntity(null);
		}

		PS_FirstPersonSpectatorComponent spectatorComp = PS_FirstPersonSpectatorComponent.GetLocal();
		if (!spectatorComp)
			return false;

		spectatorComp.RequestFlyToKillEntry(killIndex, flyToKiller);
		return true;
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
			m_wStatusHeaderIconWrap = m_wStatusTooltip.FindAnyWidget("PS_StatusHeaderIconWrap");
			m_wStatusHeaderIconBg = ImageWidget.Cast(m_wStatusTooltip.FindAnyWidget("PS_StatusHeaderIconBg"));
			m_wStatusHeaderIconCircle = ImageWidget.Cast(m_wStatusTooltip.FindAnyWidget("PS_StatusHeaderIconCircle"));
			m_wStatusHeaderIcon = ImageWidget.Cast(m_wStatusTooltip.FindAnyWidget("PS_StatusHeaderIcon"));
			m_wStatusPlayerName = RichTextWidget.Cast(m_wStatusTooltip.FindAnyWidget("PS_StatusPlayerName"));
			m_wStatusCallsign = RichTextWidget.Cast(m_wStatusTooltip.FindAnyWidget("PS_StatusCallsign"));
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
			m_wStatusBodyPartsRow = m_wStatusTooltip.FindAnyWidget("PS_StatusBodyPartsRow");
			m_wStatusBodyPartsValue = RichTextWidget.Cast(m_wStatusTooltip.FindAnyWidget("PS_StatusBodyPartsValue"));
			m_wStatusKillerRow = m_wStatusTooltip.FindAnyWidget("PS_StatusKillerRow");
			m_wStatusKillerValue = TextWidget.Cast(m_wStatusTooltip.FindAnyWidget("PS_StatusKillerValue"));
			m_wStatusKillWeaponRow = m_wStatusTooltip.FindAnyWidget("PS_StatusKillWeaponRow");
			m_wStatusKillWeaponValue = TextWidget.Cast(m_wStatusTooltip.FindAnyWidget("PS_StatusKillWeaponValue"));
			m_wStatusKillAmmoRow = m_wStatusTooltip.FindAnyWidget("PS_StatusKillAmmoRow");
			m_wStatusKillAmmoValue = TextWidget.Cast(m_wStatusTooltip.FindAnyWidget("PS_StatusKillAmmoValue"));
			m_wStatusKillDistanceRow = m_wStatusTooltip.FindAnyWidget("PS_StatusKillDistanceRow");
			m_wStatusKillDistanceValue = TextWidget.Cast(m_wStatusTooltip.FindAnyWidget("PS_StatusKillDistanceValue"));
			m_wStatusKillHitZoneRow = m_wStatusTooltip.FindAnyWidget("PS_StatusKillHitZoneRow");
			m_wStatusKillHitZoneValue = TextWidget.Cast(m_wStatusTooltip.FindAnyWidget("PS_StatusKillHitZoneValue"));
			m_wStatusFactionRow = m_wStatusTooltip.FindAnyWidget("PS_StatusFactionRow");
			m_wStatusFactionValue = TextWidget.Cast(m_wStatusTooltip.FindAnyWidget("PS_StatusFactionValue"));
			m_wStatusWeaponsRow = m_wStatusTooltip.FindAnyWidget("PS_StatusWeaponsRow");
			m_wStatusWeaponsValue = TextWidget.Cast(m_wStatusTooltip.FindAnyWidget("PS_StatusWeaponsValue"));
			m_wStatusAIStateRow = m_wStatusTooltip.FindAnyWidget("PS_StatusAIStateRow");
			m_wStatusAIStateValue = TextWidget.Cast(m_wStatusTooltip.FindAnyWidget("PS_StatusAIStateValue"));
			m_wStatusIdentityNameRow = m_wStatusTooltip.FindAnyWidget("PS_StatusIdentityNameRow");
			m_wStatusIdentityNameValue = TextWidget.Cast(m_wStatusTooltip.FindAnyWidget("PS_StatusIdentityNameValue"));
			m_wStatusBloodTypeRow = m_wStatusTooltip.FindAnyWidget("PS_StatusBloodTypeRow");
			m_wStatusBloodTypeValue = TextWidget.Cast(m_wStatusTooltip.FindAnyWidget("PS_StatusBloodTypeValue"));
			m_wStatusBornRow = m_wStatusTooltip.FindAnyWidget("PS_StatusBornRow");
			m_wStatusBornValue = TextWidget.Cast(m_wStatusTooltip.FindAnyWidget("PS_StatusBornValue"));
			m_wStatusBioBlock = m_wStatusTooltip.FindAnyWidget("PS_StatusBioBlock");
			m_wStatusBioValue = TextWidget.Cast(m_wStatusTooltip.FindAnyWidget("PS_StatusBioValue"));
			m_wStatusIdentityDividerWrap = m_wStatusTooltip.FindAnyWidget("PS_StatusIdentityDividerWrap");
			FrameSlot.SetSizeToContent(m_wStatusTooltip, true);
			m_wStatusTooltip.SetVisible(false);
		}

		m_wVehicleTooltip = GetRootWidget().FindAnyWidget("PS_VehicleTooltip");
		if (m_wVehicleTooltip)
		{
			m_wVehicleHeaderIconWrap = m_wVehicleTooltip.FindAnyWidget("PS_VehicleHeaderIconWrap");
			m_wVehicleHeaderIconBg = ImageWidget.Cast(m_wVehicleTooltip.FindAnyWidget("PS_VehicleHeaderIconBg"));
			m_wVehicleHeaderIconCircle = ImageWidget.Cast(m_wVehicleTooltip.FindAnyWidget("PS_VehicleHeaderIconCircle"));
			m_wVehicleHeaderIcon = ImageWidget.Cast(m_wVehicleTooltip.FindAnyWidget("PS_VehicleHeaderIcon"));
			m_wVehicleName = RichTextWidget.Cast(m_wVehicleTooltip.FindAnyWidget("PS_VehicleName"));
			m_wVehicleArmorRow = m_wVehicleTooltip.FindAnyWidget("PS_VehicleArmorRow");
			m_wVehicleArmorValue = TextWidget.Cast(m_wVehicleTooltip.FindAnyWidget("PS_VehicleArmorValue"));
			m_wVehicleArmorFill = m_wVehicleTooltip.FindAnyWidget("PS_VehicleArmorFill");
			m_wVehicleArmorEmpty = m_wVehicleTooltip.FindAnyWidget("PS_VehicleArmorEmpty");
			m_wVehicleFuelRow = m_wVehicleTooltip.FindAnyWidget("PS_VehicleFuelRow");
			m_wVehicleFuelValue = TextWidget.Cast(m_wVehicleTooltip.FindAnyWidget("PS_VehicleFuelValue"));
			m_wVehicleFuelFill = m_wVehicleTooltip.FindAnyWidget("PS_VehicleFuelFill");
			m_wVehicleFuelEmpty = m_wVehicleTooltip.FindAnyWidget("PS_VehicleFuelEmpty");
			m_wVehiclePartsRow = m_wVehicleTooltip.FindAnyWidget("PS_VehiclePartsRow");
			m_wVehiclePartEngineWrap = m_wVehicleTooltip.FindAnyWidget("PS_VehiclePartEngineWrap");
			m_wVehiclePartEngine = ImageWidget.Cast(m_wVehicleTooltip.FindAnyWidget("PS_VehiclePartEngine"));
			m_wVehiclePartGearboxWrap = m_wVehicleTooltip.FindAnyWidget("PS_VehiclePartGearboxWrap");
			m_wVehiclePartGearbox = ImageWidget.Cast(m_wVehicleTooltip.FindAnyWidget("PS_VehiclePartGearbox"));
			m_wVehiclePartWheelsWrap = m_wVehicleTooltip.FindAnyWidget("PS_VehiclePartWheelsWrap");
			m_wVehiclePartWheels = ImageWidget.Cast(m_wVehicleTooltip.FindAnyWidget("PS_VehiclePartWheels"));
			m_wVehiclePartFuelWrap = m_wVehicleTooltip.FindAnyWidget("PS_VehiclePartFuelWrap");
			m_wVehiclePartFuel = ImageWidget.Cast(m_wVehicleTooltip.FindAnyWidget("PS_VehiclePartFuel"));
			m_wVehiclePartRotorMainWrap = m_wVehicleTooltip.FindAnyWidget("PS_VehiclePartRotorMainWrap");
			m_wVehiclePartRotorMain = ImageWidget.Cast(m_wVehicleTooltip.FindAnyWidget("PS_VehiclePartRotorMain"));
			m_wVehiclePartRotorRearWrap = m_wVehicleTooltip.FindAnyWidget("PS_VehiclePartRotorRearWrap");
			m_wVehiclePartRotorRear = ImageWidget.Cast(m_wVehicleTooltip.FindAnyWidget("PS_VehiclePartRotorRear"));
			m_wVehiclePartFireWrap = m_wVehicleTooltip.FindAnyWidget("PS_VehiclePartFireWrap");
			m_wVehiclePartFire = ImageWidget.Cast(m_wVehicleTooltip.FindAnyWidget("PS_VehiclePartFire"));
			m_wVehicleSuppliesRow = m_wVehicleTooltip.FindAnyWidget("PS_VehicleSuppliesRow");
			m_wVehicleSuppliesValue = TextWidget.Cast(m_wVehicleTooltip.FindAnyWidget("PS_VehicleSuppliesValue"));
			m_wVehicleDriverRow = m_wVehicleTooltip.FindAnyWidget("PS_VehicleDriverRow");
			m_wVehicleDriverValue = TextWidget.Cast(m_wVehicleTooltip.FindAnyWidget("PS_VehicleDriverValue"));
			m_wVehicleGunnersRow = m_wVehicleTooltip.FindAnyWidget("PS_VehicleGunnersRow");
			m_wVehicleGunnersValue = TextWidget.Cast(m_wVehicleTooltip.FindAnyWidget("PS_VehicleGunnersValue"));
			m_wVehiclePassengersRow = m_wVehicleTooltip.FindAnyWidget("PS_VehiclePassengersRow");
			m_wVehiclePassengersValue = TextWidget.Cast(m_wVehicleTooltip.FindAnyWidget("PS_VehiclePassengersValue"));
			FrameSlot.SetSizeToContent(m_wVehicleTooltip, true);
			m_wVehicleTooltip.SetVisible(false);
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

		Widget resetCameraNavButton = GetRootWidget().FindAnyWidget("NavigationResetCamera");
		if (resetCameraNavButton)
		{
			m_bNavigationResetCamera = SCR_InputButtonComponent.Cast(resetCameraNavButton.FindHandler(SCR_InputButtonComponent));
			if (m_bNavigationResetCamera)
				m_bNavigationResetCamera.m_OnClicked.Insert(Action_ResetCamera);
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
	
	protected void TraceCursorWorldPos_C(int xs, int ys, out IEntity outTraceEnt)
	{
		outTraceEnt = null;
		WorkspaceWidget ws = GetGame().GetWorkspace();
		BaseWorld world = GetGame().GetWorld();
		if (!ws || !world)
			return;

		float xr = ws.DPIUnscale(xs);
		float yr = ws.DPIUnscale(ys);
		vector outDir;
		vector origin = ws.ProjScreenToWorld(xr, yr, outDir, world);
		TraceParam trace = new TraceParam();
		trace.Start = origin;
		trace.End = origin + outDir * 1000;
		trace.Flags = TraceFlags.ANY_CONTACT | TraceFlags.WORLD | TraceFlags.ENTS | TraceFlags.OCEAN;
		trace.LayerMask = EPhysicsLayerPresets.Projectile;
		float traceCursor = world.TraceMove(trace, null);
		m_vSelectedPosition = trace.Start + outDir * 1000 * traceCursor;
		outTraceEnt = trace.TraceEnt;
	}

	void UpdateCursorTarget()
	{
		if (IsSpectatorSettingsOpen() || !IsUIVisible() || (m_MapEntity && m_MapEntity.IsOpen()))
		{
			if (m_SelectedLabel)
				SetSelectedTarget(null);
			return;
		}

		int xs, ys;
		WidgetManager.GetMousePos(xs, ys);

		// Check icon under cursor before running a physics raycast.
		array<Widget> outWidgets = {};
		array<Widget> outWidgetsOut = {};
		WidgetManager.TraceWidgets(xs, ys, GetRootWidget(), outWidgets);
		foreach (Widget widget : outWidgets)
		{
			if (!(widget.GetFlags() & WidgetFlags.IGNORE_CURSOR))
				outWidgetsOut.Insert(widget);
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

		BaseWorld world = GetGame().GetWorld();
		if (!world)
			return;

		float now = world.GetWorldTime();
		if (now - m_fLastCursorTraceTime < CURSOR_TRACE_PERIOD_MS)
			return;

		vector camPos = vector.Zero;
		CameraManager camMgr = GetGame().GetCameraManager();
		if (camMgr && camMgr.CurrentCamera())
			camPos = camMgr.CurrentCamera().GetOrigin();

		bool mouseMoved = Math.AbsInt(xs - m_iLastCursorTraceMouseX) > 2 || Math.AbsInt(ys - m_iLastCursorTraceMouseY) > 2;
		bool camMoved = vector.DistanceSq(camPos, m_vLastCursorTraceCamPos) > 0.0025;
		if (m_fLastCursorTraceTime >= 0.0 && !mouseMoved && !camMoved)
			return;

		m_fLastCursorTraceTime = now;
		m_iLastCursorTraceMouseX = xs;
		m_iLastCursorTraceMouseY = ys;
		m_vLastCursorTraceCamPos = camPos;

		IEntity traceEnt;
		TraceCursorWorldPos_C(xs, ys, traceEnt);

		SCR_ChimeraCharacter character = SCR_ChimeraCharacter.Cast(traceEnt);
		if (character)
		{
			PS_SpectatorLabel spectatorLabel = PS_SpectatorLabel.Cast(character.FindComponent(PS_SpectatorLabel));
			if (spectatorLabel)
			{
				SetSelectedTarget(spectatorLabel.GetLabelIcon());
				return;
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
			int xs, ys;
			WidgetManager.GetMousePos(xs, ys);
			IEntity unusedEnt;
			TraceCursorWorldPos_C(xs, ys, unusedEnt);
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
		if (m_bNavigationResetCamera)
			m_bNavigationResetCamera.m_OnClicked.Remove(Action_ResetCamera);

		super.OnMenuClose();
		
		if (GetGame() && GetGame().GetCallqueue())
		{
			GetGame().GetCallqueue().Remove(RoomSwitchToGlobal);
			GetGame().GetCallqueue().Remove(ChatWrap);
			GetGame().GetCallqueue().Remove(OpenChatWrap);
		}

		// Clear static self-reference so that ResetTarget() and other external
		// callers do not dereference a destroyed menu instance after close.
		ClearStatusTooltip_C(null);
		ClearVehicleTooltip_C(null);
		m_mVehicleIcons.Clear();
		m_mIconsList.Clear();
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
					int missionEndDuration = gameModeCoop.GetMissionEndDuration();
					float timeSeconds;
					if (missionEndDuration > 0)
					{
						float startedAt = gameModeCoop.GetMissionEndStartedAt();
						if (startedAt < 0)
							timeSeconds = missionEndDuration;
						else
							timeSeconds = Math.Clamp(missionEndDuration - (gameModeCoop.GetElapsedTime() - startedAt), 0, missionEndDuration);
					}
					else
					{
						timeSeconds = gameModeCoop.GetElapsedTime() - gameModeCoop.GetGameStartElapsedTime();
						if (timeSeconds < 0 || gameModeCoop.GetGameStartTime() == 0)
							timeSeconds = 0;
					}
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

		SCR_MapEntity mapEntity = m_MapEntity;
		if (!mapEntity)
			mapEntity = SCR_MapEntity.GetMapInstance();

		bool mapOpen = mapEntity && mapEntity.IsOpen();
		bool hideIconsInPip = PS_FirstPersonSpectatorView.IsPipScopeActive();
		bool uiVisible = IsUIVisible();
		PS_SpectatorSettings settings = PS_SpectatorSettings.Get();

		bool iconsFrameVisible = !mapOpen && !hideIconsInPip && uiVisible && (settings.ShowCharacterIcons || settings.ShowVehicleIcons);
		int iconsFrameVisInt = 0;
		if (iconsFrameVisible)
			iconsFrameVisInt = 1;
		if (m_wIconsFrame && m_iLastIconsFrameVisible != iconsFrameVisInt)
		{
			m_iLastIconsFrameVisible = iconsFrameVisInt;
			m_wIconsFrame.SetVisible(iconsFrameVisible);
		}

		if (hideIconsInPip || mapOpen)
		{
			ClearStatusTooltip_C(null);
			ClearVehicleTooltip_C(null);
		}

		if (mapOpen)
		{
			spectatorLabelsManager.UpdateCharacterMarkersSpectator(mapEntity);
			spectatorLabelsManager.UpdateVehicleMarkers(mapEntity, false);
			return;
		}

		spectatorLabelsManager.UpdateVehicleMarkers(mapEntity, false);

		if (hideIconsInPip || !uiVisible)
			return;

		if (settings.ShowCharacterIcons)
		{
			m_bCharacterIconsHiddenBySetting = false;
			foreach (PS_SpectatorLabel spectatorLabel : spectatorLabelsManager.m_aSpectatorLabels)
			{
				if (spectatorLabel && !m_mIconsList.Contains(spectatorLabel))
				{
					spectatorLabel.CreateLabel(m_wIconsFrame);
					m_mIconsList.Insert(spectatorLabel, spectatorLabel);
				}
			}

			bool hasNullKeys = false;
			foreach (PS_SpectatorLabel spectatorLabel, PS_SpectatorLabel spectatorLabel2 : m_mIconsList)
			{
				if (!spectatorLabel)
				{
					hasNullKeys = true;
					continue;
				}
				spectatorLabel.UpdateLabel();
			}
			if (hasNullKeys)
			{
				while (m_mIconsList.Contains(null))
					m_mIconsList.Remove(null);
			}
		}
		else if (!m_bCharacterIconsHiddenBySetting)
		{
			m_bCharacterIconsHiddenBySetting = true;
			ClearStatusTooltip_C(null);
			bool hasNullKeysHidden = false;
			foreach (PS_SpectatorLabel spectatorLabel, PS_SpectatorLabel spectatorLabel2 : m_mIconsList)
			{
				if (!spectatorLabel)
				{
					hasNullKeysHidden = true;
					continue;
				}
				spectatorLabel.SetLabelVisible(false);
			}
			if (hasNullKeysHidden)
			{
				while (m_mIconsList.Contains(null))
					m_mIconsList.Remove(null);
			}
		}

		if (settings.ShowVehicleIcons)
		{
			m_bVehicleIconsHiddenBySetting = false;
			SyncVehicleIcons_C();
			UpdateVehicleIcons_C();
		}
		else if (!m_bVehicleIconsHiddenBySetting)
		{
			m_bVehicleIconsHiddenBySetting = true;
			ClearVehicleTooltip_C(null);
			foreach (RplId vehicleId, PS_SpectatorLabelIconVehicle icon : m_mVehicleIcons)
			{
				if (icon)
					icon.SetHiddenByLock_C(true);
			}
		}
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
		m_iLastIconsFrameVisible = -1;
		m_wIconsFrame.SetVisible(visible && (settings.ShowCharacterIcons || settings.ShowVehicleIcons) && (!m_MapEntity || !m_MapEntity.IsOpen()));
		UpdateSidesRatioVisibility(visible);
		if (m_wVoNOverlay) m_wVoNOverlay.SetVisible(visible && settings.ShowVoNOverlay);
		if (!visible)
		{
			ClearStatusTooltip_C(null);
			ClearVehicleTooltip_C(null);
			if (m_SelectedLabel)
				SetSelectedTarget(null);
		}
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
		{
			m_iLastIconsFrameVisible = -1;
			m_wIconsFrame.SetVisible((settings.ShowCharacterIcons || settings.ShowVehicleIcons) && IsUIVisible() && (!m_MapEntity || !m_MapEntity.IsOpen()));
		}
		m_bCharacterIconsHiddenBySetting = false;
		m_bVehicleIconsHiddenBySetting = false;
		UpdateSidesRatioVisibility(IsUIVisible());
		if (m_wVoNOverlay)
			m_wVoNOverlay.SetVisible(settings.ShowVoNOverlay && IsUIVisible());
		m_bStatusDetailsFilled = false;
		m_fLastVehicleTooltipUpdateTime = -1000.0;
		m_iLastVehicleTooltipMode = -1;
		if (settings.StatusTooltipMode == 0)
			ClearStatusTooltip_C(null);
		if (settings.VehicleTooltipMode == 0)
			ClearVehicleTooltip_C(null);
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
			if (PS_FirstPersonSpectatorView.IsPipScopeActive())
				return;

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
		ClearVehicleTooltip_C(null);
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

		if (!IsUIVisible() || PS_SpectatorSettings.Get().StatusTooltipMode == 0 || IsSpectatorSettingsOpen() || (m_MapEntity && m_MapEntity.IsOpen()))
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
			m_bLastTooltipFractured = false;
			m_sLastStatusBodyPartsText = string.Empty;
			m_iLastStatusBodyPartsVisible = -1;
			m_bStatusDetailsFilled = false;
			m_bLastTooltipDead = false;
			m_iLastStatusTooltipMode = -1;
			m_iLastKillHistoryCount = -1;
			m_sLastAIStateText = string.Empty;
			m_sLastCallsignText = string.Empty;
			m_iLastHealthPercent = -1;
			m_iLastBloodPercent = -1;
			m_sLastStatusPlayerName = string.Empty;
			m_LastStatusHeaderOwner = null;
			m_LastStatusHeaderFaction = null;
			m_iLastStatusHeaderDead = -1;
			m_iLastBloodBleeding = -1;
			m_sLastStatusConditionsText = string.Empty;
			m_bHasStatusTooltipPos = false;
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
		m_bLastTooltipFractured = false;
		m_sLastStatusBodyPartsText = string.Empty;
		m_iLastStatusBodyPartsVisible = -1;
		m_bStatusDetailsFilled = false;
		m_bLastTooltipDead = false;
		m_iLastStatusTooltipMode = -1;
		m_iLastKillHistoryCount = -1;
		m_sLastAIStateText = string.Empty;
		m_sLastCallsignText = string.Empty;
		m_iLastHealthPercent = -1;
		m_iLastBloodPercent = -1;
		m_sLastStatusPlayerName = string.Empty;
		m_LastStatusHeaderOwner = null;
		m_LastStatusHeaderFaction = null;
		m_iLastStatusHeaderDead = -1;
		m_iLastBloodBleeding = -1;
		m_sLastStatusConditionsText = string.Empty;
		m_bHasStatusTooltipPos = false;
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
	protected void AddStatusFractureIcon_C()
	{
		if (m_DamageStateConfig && m_DamageStateConfig.GetFracturedStateUiInfo())
		{
			AddStatusConditionIcon_C(m_DamageStateConfig.GetFracturedStateUiInfo());
			return;
		}

		if (!m_wStatusConditionsIcons)
			return;

		WorkspaceWidget ws = GetGame().GetWorkspace();
		if (!ws)
			return;

		Widget iconWidget = ws.CreateWidgets(DAMAGE_STATE_ICON_LAYOUT, m_wStatusConditionsIcons);
		if (!iconWidget)
			return;

		iconWidget.SetFlags(WidgetFlags.IGNORE_CURSOR);
		SCR_DamageStateUIComponent stateUI = SCR_DamageStateUIComponent.Cast(iconWidget.FindHandler(SCR_DamageStateUIComponent));
		if (stateUI)
			stateUI.SetSize(STATUS_CONDITION_ICON_SIZE);

		ImageWidget icon = ImageWidget.Cast(iconWidget.FindAnyWidget("Icon"));
		if (icon)
		{
			icon.LoadImageFromSet(0, MEDICAL_ICONS_IMAGESET, "Bone-Fracture_UI");
			icon.SetColor(Color.FromRGBA(226, 167, 65, 255));
			icon.SetVisible(true);
		}
		ImageWidget outline = ImageWidget.Cast(iconWidget.FindAnyWidget("Outline"));
		if (outline)
			outline.SetColor(Color.FromRGBA(226, 167, 65, 255));
		ImageWidget bg = ImageWidget.Cast(iconWidget.FindAnyWidget("Background"));
		if (bg)
			bg.SetColor(Color.FromRGBA(16, 12, 6, 255));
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
		{
			string statusName = m_StatusTooltipOwner.GetStatusPlayerName_C();
			if (statusName != m_sLastStatusPlayerName)
			{
				m_sLastStatusPlayerName = statusName;
				m_wStatusPlayerName.SetText(statusName);
			}
		}

		// Squad header line formatted like lobby slots (group callsign + custom designation),
		// falling back to individual callsign when no group is assigned.
		string callsignText = ResolveCharacterSquadCallsign_C(character);
		if (m_wStatusCallsign)
		{
			m_wStatusCallsign.SetVisible(!callsignText.IsEmpty());
			if (!callsignText.IsEmpty() && callsignText != m_sLastCallsignText)
			{
				m_wStatusCallsign.SetText(callsignText);
				m_sLastCallsignText = callsignText;
			}
		}

		DamageManagerComponent damageManager = DamageManagerComponent.Cast(character.FindComponent(DamageManagerComponent));
		SCR_CharacterDamageManagerComponent charDamageManager = SCR_CharacterDamageManagerComponent.Cast(damageManager);
		SCR_CharacterControllerComponent controller = m_StatusTooltipOwner.GetControllerComponent_C();
		bool isDead = damageManager && damageManager.GetState() == EDamageState.DESTROYED;

		UpdateStatusHeaderIcon_C(character, m_StatusTooltipOwner, isDead);

		bool showHealth = damageManager && damageManager.IsDamageHandlingEnabled() && !isDead;
		if (m_wStatusHealthRow)
			m_wStatusHealthRow.SetVisible(showHealth);
		if (showHealth)
		{
			float health = Math.Clamp(damageManager.GetHealthScaled(), 0.0, 1.0);
			int healthPercent = Math.Round(health * 100);
			if (healthPercent != m_iLastHealthPercent)
			{
				SetStatusBarValue_C(m_wStatusHealthFill, m_wStatusHealthEmpty, healthPercent / 100.0);
				if (m_wStatusHealthValue)
					m_wStatusHealthValue.SetText(string.Format("%1%%", healthPercent));
				m_iLastHealthPercent = healthPercent;
			}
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
			int bloodPercent = Math.Round(bloodLevel * 100);
			if (bloodPercent != m_iLastBloodPercent)
			{
				SetStatusBarValue_C(m_wStatusBloodFill, m_wStatusBloodEmpty, bloodPercent / 100.0);
				if (m_wStatusBloodValue)
					m_wStatusBloodValue.SetText(string.Format("%1%%", bloodPercent));
				m_iLastBloodPercent = bloodPercent;
			}
			if (m_wStatusBloodFill)
			{
				bool isBleeding = charDamageManager && charDamageManager.IsBleeding();
				int bleedingInt = 0;
				if (isBleeding)
					bleedingInt = 1;
				if (bleedingInt != m_iLastBloodBleeding)
				{
					m_iLastBloodBleeding = bleedingInt;
					if (isBleeding)
						m_wStatusBloodFill.SetColor(Color.FromRGBA(217, 56, 46, 255));
					else
						m_wStatusBloodFill.SetColor(Color.FromRGBA(226, 167, 65, 255));
				}
			}
		}

		UpdateStatusConditions_C(damageManager, charDamageManager, controller, isDead);
		UpdateStatusBodyParts_C(damageManager, charDamageManager, isDead);
		UpdateStatusDetails_C(character, m_StatusTooltipOwner, isDead);

		if (!m_wStatusTooltip.IsVisible())
			m_wStatusTooltip.SetVisible(true);
		PositionStatusTooltip_C(iconScreenPos);
	}

	//------------------------------------------------------------------------------------------------
	protected string ResolveCharacterSquadCallsign_C(SCR_ChimeraCharacter character)
	{
		if (!character)
			return string.Empty;

		SCR_AIGroup group;
		if (m_PlayableManager)
		{
			PS_PlayableComponent playable = PS_PlayableComponent.Cast(character.FindComponent(PS_PlayableComponent));
			if (playable)
				group = m_PlayableManager.GetPlayerGroupByPlayable(playable.GetRplId());
		}

		if (!group)
		{
			SCR_EditableEntityComponent editable = SCR_EditableEntityComponent.GetEditableEntity(character);
			if (editable)
			{
				SCR_EditableEntityComponent groupEntity = editable.GetAIGroup();
				if (groupEntity)
					group = SCR_AIGroup.Cast(groupEntity.GetOwner());
			}
		}

		if (group)
		{
			string groupName = PS_GroupHelper.GetGroupName(group);
			string customName = PS_GroupHelper.GetGroupNameCustom(group);
			if (!customName.IsEmpty())
				customName = WidgetManager.Translate(customName);

			if (!groupName.IsEmpty() && !customName.IsEmpty())
				return string.Format("%1 (%2)", groupName, customName);
			if (!groupName.IsEmpty())
				return groupName;
			if (!customName.IsEmpty())
				return customName;
		}

		SCR_CallsignBaseComponent callsignComponent = SCR_CallsignBaseComponent.Cast(character.FindComponent(SCR_CallsignBaseComponent));
		if (callsignComponent)
		{
			string company, platoon, squad, characterCallsign, callsignFormat;
			if (callsignComponent.GetCallsignNames(company, platoon, squad, characterCallsign, callsignFormat) && !callsignFormat.IsEmpty() && !callsignFormat.StartsWith("ERROR"))
				return WidgetManager.Translate(callsignFormat, company, platoon, squad, characterCallsign);
		}

		return string.Empty;
	}

	//------------------------------------------------------------------------------------------------
	protected void UpdateStatusHeaderIcon_C(SCR_ChimeraCharacter character, PS_SpectatorLabelIconCharacter owner, bool isDead)
	{
		if (!m_wStatusHeaderIconWrap)
			return;

		int deadInt = 0;
		if (isDead)
			deadInt = 1;
		SCR_Faction faction = SCR_Faction.Cast(character.GetFaction());
		if (m_LastStatusHeaderOwner == owner && m_LastStatusHeaderFaction == faction && m_iLastStatusHeaderDead == deadInt)
			return;

		m_LastStatusHeaderOwner = owner;
		m_LastStatusHeaderFaction = faction;
		m_iLastStatusHeaderDead = deadInt;

		SCR_EditableCharacterComponent editable = owner.GetEditableCharacterComponent_C();
		SCR_UIInfo uiInfo;
		if (editable)
			uiInfo = editable.GetInfo();

		if (!uiInfo)
		{
			m_wStatusHeaderIconWrap.SetVisible(false);
			return;
		}

		m_wStatusHeaderIconWrap.SetVisible(true);
		if (m_wStatusHeaderIcon)
			uiInfo.SetIconTo(m_wStatusHeaderIcon);

		Color bgColor = Color.FromInt(Color.GRAY);
		Color outlineColor = Color.FromInt(Color.WHITE);
		if (faction)
		{
			bgColor = faction.GetFactionColor();
			outlineColor = faction.GetOutlineFactionColor();
			if (isDead)
			{
				bgColor = PS_ColorHelper.DesaturateColor(bgColor, 0.75);
				bgColor = PS_ColorHelper.ChangeLightColor(bgColor, 0.9);
			}
		}

		if (m_wStatusHeaderIconBg)
			m_wStatusHeaderIconBg.SetColor(bgColor);
		if (m_wStatusHeaderIconCircle)
			m_wStatusHeaderIconCircle.SetColor(outlineColor);
		if (m_wStatusHeaderIcon)
			m_wStatusHeaderIcon.SetColor(outlineColor);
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
				m_bLastTooltipFractured = false;
				m_aLastActiveDamageTypes.Clear();
				ClearStatusConditionIcons_C();
				AddStatusConditionIcon_C(deathUiInfo);
			}

			if (m_wStatusConditionsText)
			{
				string translatedDead = WidgetManager.Translate(deadLabel);
				if (translatedDead != m_sLastStatusConditionsText)
				{
					m_sLastStatusConditionsText = translatedDead;
					m_wStatusConditionsText.SetText(translatedDead);
				}
			}
			m_wStatusConditionsRow.SetVisible(true);
			return;
		}

		bool isUnconscious = controller && controller.GetLifeState() == ECharacterLifeState.INCAPACITATED;
		bool isFractured = charDamageManager && (charDamageManager.GetMovementDamage() > 0 || charDamageManager.GetAimingDamage() > 0);
		array<EDamageType> activeTypes = {};
		array<string> conditionLabels = {};

		if (isUnconscious)
		{
			string unconLabel = "#PS_SpectatorStatus_Unconscious";
			if (m_DamageStateConfig && m_DamageStateConfig.GetUnconciousStateUiInfo() && !m_DamageStateConfig.GetUnconciousStateUiInfo().GetName().IsEmpty())
				unconLabel = m_DamageStateConfig.GetUnconciousStateUiInfo().GetName();
			conditionLabels.Insert(WidgetManager.Translate(unconLabel));
		}

		if (isFractured)
		{
			string fracLabel = "#PS_SpectatorStatus_Fracture";
			if (m_DamageStateConfig && m_DamageStateConfig.GetFracturedStateUiInfo() && !m_DamageStateConfig.GetFracturedStateUiInfo().GetName().IsEmpty())
				fracLabel = m_DamageStateConfig.GetFracturedStateUiInfo().GetName();
			conditionLabels.Insert(WidgetManager.Translate(fracLabel));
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

		if (!isUnconscious && !isFractured && activeTypes.IsEmpty())
		{
			if (m_iLastConditionMode != 0)
			{
				m_iLastConditionMode = 0;
				m_bLastTooltipUnconscious = false;
				m_bLastTooltipFractured = false;
				m_aLastActiveDamageTypes.Clear();
				ClearStatusConditionIcons_C();
			}
			m_wStatusConditionsRow.SetVisible(false);
			return;
		}

		bool changed = (m_iLastConditionMode != 1) || (m_bLastTooltipUnconscious != isUnconscious) || (m_bLastTooltipFractured != isFractured) || (activeTypes.Count() != m_aLastActiveDamageTypes.Count());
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
				if (isFractured)
					AddStatusFractureIcon_C();
				foreach (EDamageType dmgType : activeTypes)
					AddStatusConditionIcon_C(m_DamageStateConfig.GetUiInfo(dmgType));
			}
			m_iLastConditionMode = 1;
			m_bLastTooltipUnconscious = isUnconscious;
			m_bLastTooltipFractured = isFractured;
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
			if (joined != m_sLastStatusConditionsText)
			{
				m_sLastStatusConditionsText = joined;
				m_wStatusConditionsText.SetText(joined);
			}
		}
		m_wStatusConditionsRow.SetVisible(true);
	}

	//------------------------------------------------------------------------------------------------
	protected string GetCharacterHitZoneGroupName_C(ECharacterHitZoneGroup group)
	{
		switch (group)
		{
			case ECharacterHitZoneGroup.HEAD: return WidgetManager.Translate("#PS_SpectatorStatus_Head");
			case ECharacterHitZoneGroup.UPPERTORSO: return WidgetManager.Translate("#PS_SpectatorStatus_UpperTorso");
			case ECharacterHitZoneGroup.LOWERTORSO: return WidgetManager.Translate("#PS_SpectatorStatus_LowerTorso");
			case ECharacterHitZoneGroup.LEFTARM: return WidgetManager.Translate("#PS_SpectatorStatus_LeftArm");
			case ECharacterHitZoneGroup.RIGHTARM: return WidgetManager.Translate("#PS_SpectatorStatus_RightArm");
			case ECharacterHitZoneGroup.LEFTLEG: return WidgetManager.Translate("#PS_SpectatorStatus_LeftLeg");
			case ECharacterHitZoneGroup.RIGHTLEG: return WidgetManager.Translate("#PS_SpectatorStatus_RightLeg");
		}
		return string.Empty;
	}

	//------------------------------------------------------------------------------------------------
	protected void UpdateStatusBodyParts_C(DamageManagerComponent damageManager, SCR_CharacterDamageManagerComponent charDamageManager, bool isDead)
	{
		if (!m_wStatusBodyPartsRow)
			return;

		if (isDead || !damageManager)
		{
			if (m_iLastStatusBodyPartsVisible != 0)
			{
				m_iLastStatusBodyPartsVisible = 0;
				m_wStatusBodyPartsRow.SetVisible(false);
			}
			return;
		}

		array<ECharacterHitZoneGroup> groups = {
			ECharacterHitZoneGroup.HEAD,
			ECharacterHitZoneGroup.UPPERTORSO,
			ECharacterHitZoneGroup.LOWERTORSO,
			ECharacterHitZoneGroup.LEFTARM,
			ECharacterHitZoneGroup.RIGHTARM,
			ECharacterHitZoneGroup.LEFTLEG,
			ECharacterHitZoneGroup.RIGHTLEG
		};

		array<int> sev = {0, 0, 0, 0, 0, 0, 0};
		array<bool> bleeding = {false, false, false, false, false, false, false};
		array<bool> tourniquet = {false, false, false, false, false, false, false};

		array<HitZone> hitZones = {};
		damageManager.GetAllHitZones(hitZones);
		foreach (HitZone hz : hitZones)
		{
			SCR_CharacterHitZone charHZ = SCR_CharacterHitZone.Cast(hz);
			if (!charHZ)
				continue;

			int idx = groups.Find(charHZ.GetHitZoneGroup());
			if (idx < 0)
				continue;

			EDamageState state = charHZ.GetDamageState();
			if (state == EDamageState.DESTROYED)
				sev[idx] = 2;
			else if (state > EDamageState.DESTROYED && sev[idx] < 1)
				sev[idx] = 1;

			if (charHZ.GetDamageOverTime(EDamageType.BLEEDING) > 0)
				bleeding[idx] = true;
		}

		string partsText;
		for (int i = 0; i < 7; i++)
		{
			if (charDamageManager && charDamageManager.GetGroupTourniquetted(groups[i]))
				tourniquet[i] = true;

			if (sev[i] == 0 && !bleeding[i] && !tourniquet[i])
				continue;

			string partName = GetCharacterHitZoneGroupName_C(groups[i]);
			if (partName.IsEmpty())
				continue;

			string tags;
			if (bleeding[i])
				tags = WidgetManager.Translate("#PS_SpectatorStatus_BleedingShort");
			if (tourniquet[i])
			{
				string tqLabel = WidgetManager.Translate("#PS_SpectatorStatus_TourniquetShort");
				if (tags.IsEmpty())
					tags = tqLabel;
				else
					tags += ", " + tqLabel;
			}
			if (!tags.IsEmpty())
				partName += " (" + tags + ")";

			string colorTag;
			if (sev[i] >= 2 || bleeding[i])
				colorTag = "<color rgba=\"217,56,46,255\">";
			else
				colorTag = "<color rgba=\"226,167,65,255\">";

			if (!partsText.IsEmpty())
				partsText += ", ";
			partsText += colorTag + partName + "</color>";
		}

		bool show = !partsText.IsEmpty();
		int showInt = 0;
		if (show)
			showInt = 1;

		if (m_iLastStatusBodyPartsVisible != showInt)
		{
			m_iLastStatusBodyPartsVisible = showInt;
			m_wStatusBodyPartsRow.SetVisible(show);
		}

		if (show && m_wStatusBodyPartsValue && partsText != m_sLastStatusBodyPartsText)
		{
			m_sLastStatusBodyPartsText = partsText;
			m_wStatusBodyPartsValue.SetText(partsText);
		}
	}

	//------------------------------------------------------------------------------------------------
	//! GM-style details for the character status card: static fields (faction,
	//! weapons, identity block) are filled once per hover owner, AI state is
	//! refreshed every frame. Data comes from the same components the editor
	//! tooltip detail classes read, so no GM-only state is needed.
	protected void UpdateStatusDetails_C(SCR_ChimeraCharacter character, PS_SpectatorLabelIconCharacter owner, bool isDead)
	{
		if (!character)
			return;

		int tooltipMode = PS_SpectatorSettings.Get().StatusTooltipMode;
		int killHistoryCount = 0;
		PS_KillListManager killMgr = PS_KillListManager.GetInstance();
		if (killMgr)
			killHistoryCount = killMgr.GetKillHistory().Count();

		if (m_bLastTooltipDead != isDead || m_iLastStatusTooltipMode != tooltipMode || (isDead && m_iLastKillHistoryCount != killHistoryCount))
		{
			m_bStatusDetailsFilled = false;
			m_bLastTooltipDead = isDead;
			m_iLastStatusTooltipMode = tooltipMode;
			m_iLastKillHistoryCount = killHistoryCount;
		}

		// Compact mode keeps header, vitals, and killer line for dead units;
		// extended detail rows stay hidden until StatusTooltipMode >= 2.
		if (tooltipMode < 2)
		{
			HideStatusDetailRows_C();
			if (isDead && tooltipMode >= 1)
			{
				if (!m_bStatusDetailsFilled)
				{
					FillStatusKillDetails_C(character, tooltipMode);
					m_bStatusDetailsFilled = true;
				}
			}
			else
			{
				HideStatusKillRows_C();
			}
			return;
		}

		if (!m_bStatusDetailsFilled)
		{
			FillStatusStaticDetails_C(character, owner, isDead);
			if (isDead)
				FillStatusKillDetails_C(character, tooltipMode);
			else
				HideStatusKillRows_C();
			m_bStatusDetailsFilled = true;
		}

		if (isDead)
		{
			if (m_wStatusAIStateRow)
				m_wStatusAIStateRow.SetVisible(false);
		}
		else
		{
			UpdateStatusAIState_C(character);
		}
	}

	//------------------------------------------------------------------------------------------------
	protected void HideStatusKillRows_C()
	{
		if (m_wStatusKillerRow)
			m_wStatusKillerRow.SetVisible(false);
		if (m_wStatusKillWeaponRow)
			m_wStatusKillWeaponRow.SetVisible(false);
		if (m_wStatusKillAmmoRow)
			m_wStatusKillAmmoRow.SetVisible(false);
		if (m_wStatusKillDistanceRow)
			m_wStatusKillDistanceRow.SetVisible(false);
		if (m_wStatusKillHitZoneRow)
			m_wStatusKillHitZoneRow.SetVisible(false);
	}

	//------------------------------------------------------------------------------------------------
	protected void FillStatusKillDetails_C(SCR_ChimeraCharacter character, int tooltipMode)
	{
		HideStatusKillRows_C();

		if (!character || tooltipMode < 1)
			return;

		int victimPlayerId = 0;
		PS_PlayableComponent playable = PS_PlayableComponent.Cast(character.FindComponent(PS_PlayableComponent));
		if (playable && m_PlayableManager)
		{
			victimPlayerId = m_PlayableManager.GetPlayerByPlayableRemembered(playable.GetRplId());
			if (victimPlayerId <= 0)
				victimPlayerId = m_PlayableManager.GetPlayerByPlayable(playable.GetRplId());
		}
		if (victimPlayerId <= 0)
		{
			SCR_EditableEntityComponent editable = SCR_EditableEntityComponent.GetEditableEntity(character);
			if (editable)
				victimPlayerId = editable.GetPlayerID();
		}
		if (victimPlayerId <= 0)
		{
			PlayerManager pm = GetGame().GetPlayerManager();
			if (pm)
				victimPlayerId = pm.GetPlayerIdFromControlledEntity(character);
		}

		PS_KillListManager killMgr = PS_KillListManager.GetInstance();
		if (!killMgr || victimPlayerId <= 0)
			return;

		PS_KillInfo killInfo = killMgr.GetLatestKillForVictim(victimPlayerId);
		if (!killInfo)
			return;

		bool isSelfKill = (killInfo.m_iKillerPlayerId > 0 && killInfo.m_iKillerPlayerId == killInfo.m_iVictimPlayerId);
		string killerText;
		Color killerColor = Color.FromRGBA(240, 240, 240, 255);

		if (isSelfKill)
		{
			killerText = WidgetManager.Translate("#PS_SpectatorStatus_Suicide");
		}
		else if (killInfo.m_iKillerPlayerId > 0)
		{
			killerText = killInfo.GetKillerDisplayName();
			if (!killInfo.m_sKillerFactionKey.IsEmpty() && killInfo.m_sKillerFactionKey != "-")
			{
				string killerFaction = killInfo.GetKillerFactionDisplayName();
				if (!killerFaction.IsEmpty() && killerFaction.Length() > 1)
					killerText = killerText + " (" + killerFaction + ")";
			}
			if (killInfo.m_bIsTeamKill)
			{
				killerText = killerText + " [TK]";
				killerColor = Color.FromRGBA(235, 82, 82, 255);
			}
		}
		else
		{
			string cause = killInfo.GetWeaponDisplayName();
			if (cause != "" && cause != "—")
				killerText = cause;
			else
				killerText = WidgetManager.Translate("#PS_SpectatorStatus_UnknownKiller");
		}

		if (m_wStatusKillerRow && m_wStatusKillerValue && !killerText.IsEmpty())
		{
			m_wStatusKillerValue.SetText(killerText);
			m_wStatusKillerValue.SetColor(killerColor);
			m_wStatusKillerRow.SetVisible(true);
		}

		if (tooltipMode < 2)
			return;

		string weapon = killInfo.GetWeaponDisplayName();
		if (m_wStatusKillWeaponRow && m_wStatusKillWeaponValue && weapon != "" && weapon != "—")
		{
			m_wStatusKillWeaponValue.SetText(weapon);
			m_wStatusKillWeaponRow.SetVisible(true);
		}

		string ammoText = killInfo.GetFormattedCaliber();
		string ammoType = killInfo.GetAmmoTypeName();
		if (ammoType != "" && ammoType != "-" && (!ammoType.ToInt() || ammoType == "0"))
		{
			if (ammoText != "" && ammoText != "-")
				ammoText = ammoText + " · " + ammoType;
			else
				ammoText = ammoType;
		}
		if (m_wStatusKillAmmoRow && m_wStatusKillAmmoValue && ammoText != "" && ammoText != "-" && ammoText != "—")
		{
			m_wStatusKillAmmoValue.SetText(ammoText);
			m_wStatusKillAmmoRow.SetVisible(true);
		}

		bool hideDistance = (killInfo.m_sWeaponName == "#PS-KillList_CauseFall" || killInfo.m_sWeaponName == "#PS-KillList_CauseBleeding");
		string distStr = killInfo.GetFormattedDistance();
		if (!hideDistance && m_wStatusKillDistanceRow && m_wStatusKillDistanceValue && distStr != "" && distStr != "—")
		{
			m_wStatusKillDistanceValue.SetText(distStr);
			m_wStatusKillDistanceRow.SetVisible(true);
		}

		string hitZone = killInfo.GetLocalizedHitZone();
		if (m_wStatusKillHitZoneRow && m_wStatusKillHitZoneValue && hitZone != "")
		{
			m_wStatusKillHitZoneValue.SetText(hitZone);
			if (killInfo.m_eLastHitZoneGroup == ECharacterHitZoneGroup.HEAD)
				m_wStatusKillHitZoneValue.SetColor(Color.FromRGBA(235, 82, 82, 255));
			else
				m_wStatusKillHitZoneValue.SetColor(Color.FromRGBA(240, 240, 240, 255));
			m_wStatusKillHitZoneRow.SetVisible(true);
		}
	}

	//------------------------------------------------------------------------------------------------
	protected void HideStatusDetailRows_C()
	{
		if (m_wStatusFactionRow)
			m_wStatusFactionRow.SetVisible(false);
		if (m_wStatusWeaponsRow)
			m_wStatusWeaponsRow.SetVisible(false);
		if (m_wStatusAIStateRow)
			m_wStatusAIStateRow.SetVisible(false);
		if (m_wStatusIdentityNameRow)
			m_wStatusIdentityNameRow.SetVisible(false);
		if (m_wStatusBloodTypeRow)
			m_wStatusBloodTypeRow.SetVisible(false);
		if (m_wStatusBornRow)
			m_wStatusBornRow.SetVisible(false);
		if (m_wStatusBioBlock)
			m_wStatusBioBlock.SetVisible(false);
		if (m_wStatusIdentityDividerWrap)
			m_wStatusIdentityDividerWrap.SetVisible(false);
	}

	//------------------------------------------------------------------------------------------------
	protected void FillStatusStaticDetails_C(SCR_ChimeraCharacter character, PS_SpectatorLabelIconCharacter owner, bool isDead)
	{
		if (m_wStatusFactionRow)
			m_wStatusFactionRow.SetVisible(false);
		if (m_wStatusWeaponsRow)
			m_wStatusWeaponsRow.SetVisible(false);
		if (m_wStatusIdentityNameRow)
			m_wStatusIdentityNameRow.SetVisible(false);
		if (m_wStatusBloodTypeRow)
			m_wStatusBloodTypeRow.SetVisible(false);
		if (m_wStatusBornRow)
			m_wStatusBornRow.SetVisible(false);
		if (m_wStatusBioBlock)
			m_wStatusBioBlock.SetVisible(false);
		if (m_wStatusIdentityDividerWrap)
			m_wStatusIdentityDividerWrap.SetVisible(false);

		bool showIdentitySection = false;

		// Faction
		SCR_Faction faction = SCR_Faction.Cast(character.GetFaction());
		if (faction && m_wStatusFactionRow && m_wStatusFactionValue)
		{
			m_wStatusFactionValue.SetText(faction.GetFactionName());
			m_wStatusFactionRow.SetVisible(true);
		}

		// Weapons (grenade slot skipped, hidden when dead, same as SCR_WeaponsTooltipDetail)
		BaseWeaponManagerComponent weaponManager = BaseWeaponManagerComponent.Cast(character.FindComponent(BaseWeaponManagerComponent));
		if (!isDead && weaponManager && m_wStatusWeaponsRow && m_wStatusWeaponsValue)
		{
			array<WeaponSlotComponent> weapons = {};
			weaponManager.GetWeaponsSlots(weapons);

			string weaponsText;
			foreach (WeaponSlotComponent weapon : weapons)
			{
				if (!weapon || weapon.GetWeaponSlotType() == "grenade")
					continue;

				WeaponUIInfo info = WeaponUIInfo.Cast(weapon.GetUIInfo());
				if (!info || info.GetName().IsEmpty())
					continue;

				if (!weaponsText.IsEmpty())
					weaponsText += "\n";
				weaponsText += info.GetName();
			}

			if (weaponsText.IsEmpty())
				weaponsText = "#AR-Editor_TooltipDetail_Weapons_None";

			m_wStatusWeaponsValue.SetText(weaponsText);
			m_wStatusWeaponsRow.SetVisible(true);
		}

		if (!PS_SpectatorSettings.Get().ShowStatusTooltipBio)
			return;

		SCR_IdentityManagerComponent identityManager = SCR_IdentityManagerComponent.GetInstance();
		SCR_EditableEntityComponent editable = SCR_EditableEntityComponent.GetEditableEntity(character);
		int playerId = 0;
		if (editable)
			playerId = editable.GetPlayerID();

		// Identity name (full name hidden for players when the game hides it)
		if (m_wStatusIdentityNameRow && m_wStatusIdentityNameValue && !(playerId > 0 && identityManager && identityManager.ShowPlayerNameOnIdentityItem()))
		{
			SCR_CharacterIdentityComponent charIdentity = SCR_CharacterIdentityComponent.Cast(character.FindComponent(CharacterIdentityComponent));
			if (charIdentity)
			{
				string format, fistName, alias, surName;
				charIdentity.GetFormattedFullName(format, fistName, alias, surName);
				if (!format.IsEmpty())
				{
					m_wStatusIdentityNameValue.SetTextFormat(format, fistName, alias, surName);
					m_wStatusIdentityNameRow.SetVisible(true);
					showIdentitySection = true;
				}
			}
		}

		// Blood type
		if (identityManager && m_wStatusBloodTypeRow && m_wStatusBloodTypeValue)
		{
			SCR_ExtendedCharacterIdentityComponent extCharIdentity = SCR_ExtendedCharacterIdentityComponent.Cast(character.FindComponent(SCR_ExtendedCharacterIdentityComponent));
			if (extCharIdentity)
			{
				SCR_ExtendedCharacterIdentity extIdentity = SCR_ExtendedCharacterIdentity.Cast(extCharIdentity.GetExtendedIdentity());
				if (extIdentity)
				{
					SCR_UIInfo bloodInfo = identityManager.GetBloodTypeUIInfo(extIdentity.GetBloodType());
					if (bloodInfo)
					{
						bloodInfo.SetNameTo(m_wStatusBloodTypeValue);
						m_wStatusBloodTypeRow.SetVisible(true);
						showIdentitySection = true;
					}
				}
			}
		}

		SCR_ExtendedIdentityComponent extIdentityComponent = SCR_ExtendedIdentityComponent.Cast(character.FindComponent(SCR_ExtendedIdentityComponent));

		// Born (creation day + place of origin)
		if (identityManager && extIdentityComponent && m_wStatusBornRow && m_wStatusBornValue)
		{
			string bornText;
			string format, day, month, year, age;
			if (identityManager.GetCreationdayString(extIdentityComponent, format, day, month, year, age) && !format.IsEmpty())
			{
				bornText = WidgetManager.Translate(format);
				bornText = string.Format(bornText, day, month, year, age);
			}

			SCR_ExtendedIdentity extIdentity = extIdentityComponent.GetExtendedIdentity();
			if (extIdentity)
			{
				SCR_UIInfo placeInfo = extIdentity.GetPlaceOfOriginUIInfo();
				if (placeInfo && !placeInfo.GetName().IsEmpty())
				{
					if (!bornText.IsEmpty())
						bornText += "\n";
					bornText += placeInfo.GetName();
				}
			}

			if (!bornText.IsEmpty())
			{
				m_wStatusBornValue.SetText(bornText);
				m_wStatusBornRow.SetVisible(true);
				showIdentitySection = true;
			}
		}

		// Bio
		if (extIdentityComponent && m_wStatusBioBlock && m_wStatusBioValue)
		{
			SCR_IdentityBio bio = extIdentityComponent.GetIdentityBio();
			if (bio && !bio.GetBioText().IsEmpty())
			{
				m_wStatusBioValue.SetText(bio.GetBioText());
				m_wStatusBioBlock.SetVisible(true);
				showIdentitySection = true;
			}
		}

		if (m_wStatusIdentityDividerWrap)
			m_wStatusIdentityDividerWrap.SetVisible(showIdentitySection);
	}

	//------------------------------------------------------------------------------------------------
	protected void UpdateStatusAIState_C(SCR_ChimeraCharacter character)
	{
		if (!m_wStatusAIStateRow || !m_wStatusAIStateValue)
			return;

		string stateText;

		SCR_EditableEntityComponent editable = SCR_EditableEntityComponent.GetEditableEntity(character);
		if (editable && editable.GetPlayerID() <= 0)
		{
			SCR_EditableGroupComponent group = SCR_EditableGroupComponent.Cast(editable);
			if (!group)
				group = SCR_EditableGroupComponent.Cast(editable.GetParentEntity());

			if (group && group.GetOwner())
			{
				SCR_AIGroupInfoComponent groupInfo = SCR_AIGroupInfoComponent.Cast(group.GetOwner().FindComponent(SCR_AIGroupInfoComponent));
				if (groupInfo)
				{
					EGroupControlMode mode = groupInfo.GetGroupControlMode();
					if (mode == EGroupControlMode.IDLE || mode == EGroupControlMode.NONE)
						stateText = "#AR-Editor_TooltipDetail_AiState_Idle";
					else if (mode == EGroupControlMode.AUTONOMOUS)
						stateText = "#AR-Editor_TooltipDetail_AiState_Autonomous";
					else if (mode == EGroupControlMode.FOLLOWING_WAYPOINT)
						stateText = "#AR-Editor_TooltipDetail_AiState_Order";
				}
			}
		}

		m_wStatusAIStateRow.SetVisible(!stateText.IsEmpty());
		if (!stateText.IsEmpty() && stateText != m_sLastAIStateText)
		{
			m_wStatusAIStateValue.SetText(stateText);
			m_sLastAIStateText = stateText;
		}
	}

	//------------------------------------------------------------------------------------------------
	protected void UpdateVehicleHeaderIcon_C(PS_SpectatorLabelIconVehicle owner, bool isDestroyed)
	{
		if (!m_wVehicleHeaderIconWrap)
			return;

		int destroyedInt = 0;
		if (isDestroyed)
			destroyedInt = 1;
		SCR_Faction faction = owner.GetFaction_C();
		if (m_LastVehicleHeaderOwner == owner && m_LastVehicleHeaderFaction == faction && m_iLastVehicleHeaderDestroyed == destroyedInt)
			return;

		m_LastVehicleHeaderOwner = owner;
		m_LastVehicleHeaderFaction = faction;
		m_iLastVehicleHeaderDestroyed = destroyedInt;

		SCR_UIInfo uiInfo = owner.GetVehicleUIInfo_C();
		if (!uiInfo)
		{
			m_wVehicleHeaderIconWrap.SetVisible(false);
			return;
		}

		m_wVehicleHeaderIconWrap.SetVisible(true);
		bool hasIcon = false;
		if (m_wVehicleHeaderIcon)
		{
			hasIcon = uiInfo.SetIconTo(m_wVehicleHeaderIcon);
			m_wVehicleHeaderIcon.SetVisible(hasIcon);
		}

		Color bgColor;
		Color outlineColor;
		if (faction && !isDestroyed)
		{
			bgColor = faction.GetFactionColor();
			outlineColor = faction.GetOutlineFactionColor();
		}
		else if (isDestroyed)
		{
			bgColor = UIColors.EDITOR_ICON_COLOR_DESTROYED;
			outlineColor = Color.FromInt(Color.BLACK);
		}
		else
		{
			bgColor = UIColors.EDITOR_ICON_COLOR_NEUTRAL;
			outlineColor = Color.FromInt(Color.BLACK);
		}

		if (m_wVehicleHeaderIconBg)
			m_wVehicleHeaderIconBg.SetColor(bgColor);
		if (m_wVehicleHeaderIconCircle)
			m_wVehicleHeaderIconCircle.SetColor(outlineColor);
		if (m_wVehicleHeaderIcon)
			m_wVehicleHeaderIcon.SetColor(outlineColor);
	}

	//------------------------------------------------------------------------------------------------
	protected void ResetVehicleTooltipCache_C()
	{
		m_fLastVehicleTooltipUpdateTime = -1000.0;
		m_sLastVehicleTooltipName = string.Empty;
		m_LastVehicleHeaderOwner = null;
		m_LastVehicleHeaderFaction = null;
		m_iLastVehicleHeaderDestroyed = -1;
		m_iLastVehicleArmorPercent = -2;
		m_iLastVehicleFuelPercent = -2;
		m_iLastVehiclePartsVisible = -1;
		m_iLastVehiclePartEngine = -1;
		m_iLastVehiclePartGearbox = -1;
		m_iLastVehiclePartWheels = -1;
		m_iLastVehiclePartFuel = -1;
		m_iLastVehiclePartRotorMain = -1;
		m_iLastVehiclePartRotorRear = -1;
		m_iLastVehiclePartFire = -1;
		m_iLastVehicleGearboxHeli = -1;
		m_sLastVehicleSuppliesText = string.Empty;
		m_iLastVehicleSuppliesVisible = -1;
		m_sLastVehicleDriverText = string.Empty;
		m_iLastVehicleDriverVisible = -1;
		m_sLastVehicleGunnersText = string.Empty;
		m_iLastVehicleGunnersVisible = -1;
		m_iLastVehiclePassOccupied = -1;
		m_iLastVehiclePassTotal = -1;
		m_iLastVehiclePassVisible = -1;
		m_iLastVehicleTooltipMode = -1;
		m_bHasVehicleTooltipPos = false;
	}

	//------------------------------------------------------------------------------------------------
	void ShowVehicleTooltip_C(PS_SpectatorLabelIconVehicle owner)
	{
		if (!owner || !m_wVehicleTooltip)
			return;

		if (!IsUIVisible() || PS_SpectatorSettings.Get().VehicleTooltipMode == 0 || IsSpectatorSettingsOpen() || (m_MapEntity && m_MapEntity.IsOpen()))
		{
			ClearVehicleTooltip_C(null);
			return;
		}

		if (!owner.IsStatusTooltipEligible_C())
		{
			ClearVehicleTooltip_C(owner);
			return;
		}

		if (m_VehicleTooltipOwner != owner)
		{
			ResetVehicleTooltipCache_C();
			m_VehicleTooltipOwner = owner;
		}
		UpdateVehicleTooltip_C();
	}

	//------------------------------------------------------------------------------------------------
	//! Clears the vehicle card only when owner is null or matches the active hover owner.
	void ClearVehicleTooltip_C(PS_SpectatorLabelIconVehicle owner)
	{
		if (owner && m_VehicleTooltipOwner != owner)
			return;

		m_VehicleTooltipOwner = null;
		ResetVehicleTooltipCache_C();

		if (m_wVehicleTooltip)
			m_wVehicleTooltip.SetVisible(false);
	}

	//------------------------------------------------------------------------------------------------
	protected void UpdateVehicleTooltip_C()
	{
		if (!m_VehicleTooltipOwner || !m_wVehicleTooltip)
			return;

		int tooltipMode = PS_SpectatorSettings.Get().VehicleTooltipMode;
		if (!IsUIVisible() || tooltipMode == 0 || IsSpectatorSettingsOpen() || (m_MapEntity && m_MapEntity.IsOpen()) || !m_VehicleTooltipOwner.IsStatusTooltipEligible_C())
		{
			ClearVehicleTooltip_C(null);
			return;
		}

		Vehicle vehicle = m_VehicleTooltipOwner.GetVehicle_C();
		if (!vehicle)
		{
			ClearVehicleTooltip_C(null);
			return;
		}

		vector iconScreenPos;
		if (!m_VehicleTooltipOwner.GetScreenPosition_C(iconScreenPos))
		{
			ClearVehicleTooltip_C(null);
			return;
		}

		BaseWorld world = GetGame().GetWorld();
		float now = 0.0;
		if (world)
			now = world.GetWorldTime();

		bool refreshContent = (m_fLastVehicleTooltipUpdateTime < 0.0)
			|| (m_iLastVehicleTooltipMode != tooltipMode)
			|| (now - m_fLastVehicleTooltipUpdateTime >= VEHICLE_TOOLTIP_UPDATE_MS);

		if (refreshContent)
		{
			m_fLastVehicleTooltipUpdateTime = now;
			m_iLastVehicleTooltipMode = tooltipMode;

			if (m_wVehicleName)
			{
				string vehName = m_VehicleTooltipOwner.GetVehicleName_C();
				if (vehName != m_sLastVehicleTooltipName)
				{
					m_sLastVehicleTooltipName = vehName;
					m_wVehicleName.SetText(vehName);
				}
			}

			DamageManagerComponent damageManager = DamageManagerComponent.Cast(vehicle.FindComponent(DamageManagerComponent));
			bool isDestroyed = damageManager && damageManager.GetState() == EDamageState.DESTROYED;

			UpdateVehicleHeaderIcon_C(m_VehicleTooltipOwner, isDestroyed);

			// Armor
			bool showArmor = damageManager && damageManager.IsDamageHandlingEnabled() && !isDestroyed;
			int armorPercent = -1;
			if (showArmor)
			{
				float health = Math.Clamp(damageManager.GetHealthScaled(), 0.0, 1.0);
				armorPercent = Math.Round(health * 100);
			}
			if (armorPercent != m_iLastVehicleArmorPercent)
			{
				bool hadArmor = m_iLastVehicleArmorPercent != -2;
				bool prevShowArmor = m_iLastVehicleArmorPercent >= 0;
				m_iLastVehicleArmorPercent = armorPercent;
				if (m_wVehicleArmorRow && (!hadArmor || prevShowArmor != showArmor))
					m_wVehicleArmorRow.SetVisible(showArmor);
				if (showArmor)
				{
					SetStatusBarValue_C(m_wVehicleArmorFill, m_wVehicleArmorEmpty, armorPercent / 100.0);
					if (m_wVehicleArmorValue)
						m_wVehicleArmorValue.SetText(string.Format("%1%%", armorPercent));
				}
			}

			// Fuel (fuel storage nodes ignored, same as the GM vehicle tooltip)
			bool showFuel = false;
			float fuelPercentage = 0.0;
			if (!isDestroyed)
			{
				array<SCR_FuelManagerComponent> fuelManagers = {};
				SCR_FuelManagerComponent.GetAllFuelManagers(vehicle, fuelManagers);
				if (!fuelManagers.IsEmpty())
				{
					float totalFuel, totalMaxFuel;
					SCR_FuelManagerComponent.GetTotalValuesOfFuelNodesOfFuelManagers(fuelManagers, totalFuel, totalMaxFuel, fuelPercentage, 0, SCR_EFuelNodeTypeFlag.IS_FUEL_STORAGE);
					showFuel = totalMaxFuel > 0.0;
				}
			}
			int fuelPercent = -1;
			if (showFuel)
			{
				fuelPercentage = Math.Clamp(fuelPercentage, 0.0, 1.0);
				fuelPercent = Math.Round(fuelPercentage * 100);
			}
			if (fuelPercent != m_iLastVehicleFuelPercent)
			{
				m_iLastVehicleFuelPercent = fuelPercent;
				if (m_wVehicleFuelRow)
					m_wVehicleFuelRow.SetVisible(showFuel);
				if (showFuel)
				{
					SetStatusBarValue_C(m_wVehicleFuelFill, m_wVehicleFuelEmpty, fuelPercent / 100.0);
					if (m_wVehicleFuelValue)
						m_wVehicleFuelValue.SetText(string.Format("%1%%", fuelPercent));
				}
			}

			UpdateVehicleParts_C(vehicle, damageManager, isDestroyed);

			// Compact mode shows vitals only (name + armor/fuel bars); supplies
			// and compartments are extended-only.
			bool extended = tooltipMode >= 2;

			// Supplies (stored supplies by default, same as SCR_ResourceStorageTooltipDetail)
			bool showSupplies = false;
			string suppliesText;
			if (extended && !isDestroyed)
			{
				SCR_ResourceComponent resourceComponent = SCR_ResourceComponent.FindResourceComponent(vehicle);
				if (resourceComponent)
				{
					float stored, maxStored;
					if (SCR_ResourceSystemHelper.GetStoredAndMaxResources(resourceComponent, stored, maxStored))
					{
						suppliesText = string.Format("%1 / %2", SCR_ResourceSystemHelper.SuppliesToString(stored), SCR_ResourceSystemHelper.SuppliesToString(maxStored));
						showSupplies = true;
					}
				}
			}
			int suppliesVisInt = 0;
			if (showSupplies)
				suppliesVisInt = 1;
			if (m_wVehicleSuppliesRow && m_iLastVehicleSuppliesVisible != suppliesVisInt)
			{
				m_iLastVehicleSuppliesVisible = suppliesVisInt;
				m_wVehicleSuppliesRow.SetVisible(showSupplies);
			}
			if (showSupplies && m_wVehicleSuppliesValue && suppliesText != m_sLastVehicleSuppliesText)
			{
				m_sLastVehicleSuppliesText = suppliesText;
				m_wVehicleSuppliesValue.SetText(suppliesText);
			}

			// Compartments: driver / gunners by name, passengers as occupied/total
			SCR_BaseCompartmentManagerComponent compartmentManager;
			if (extended && !isDestroyed)
				compartmentManager = SCR_BaseCompartmentManagerComponent.Cast(vehicle.FindComponent(SCR_BaseCompartmentManagerComponent));

			string driverText;
			bool showDriver = extended && !isDestroyed && compartmentManager && GetVehicleCompartmentText_C(compartmentManager, ECompartmentType.PILOT, driverText);
			int driverVisInt = 0;
			if (showDriver)
				driverVisInt = 1;
			if (m_wVehicleDriverRow && m_iLastVehicleDriverVisible != driverVisInt)
			{
				m_iLastVehicleDriverVisible = driverVisInt;
				m_wVehicleDriverRow.SetVisible(showDriver);
			}
			if (showDriver && m_wVehicleDriverValue && driverText != m_sLastVehicleDriverText)
			{
				m_sLastVehicleDriverText = driverText;
				m_wVehicleDriverValue.SetText(driverText);
			}

			string gunnersText;
			bool showGunners = extended && !isDestroyed && compartmentManager && GetVehicleCompartmentText_C(compartmentManager, ECompartmentType.TURRET, gunnersText);
			int gunnersVisInt = 0;
			if (showGunners)
				gunnersVisInt = 1;
			if (m_wVehicleGunnersRow && m_iLastVehicleGunnersVisible != gunnersVisInt)
			{
				m_iLastVehicleGunnersVisible = gunnersVisInt;
				m_wVehicleGunnersRow.SetVisible(showGunners);
			}
			if (showGunners && m_wVehicleGunnersValue && gunnersText != m_sLastVehicleGunnersText)
			{
				m_sLastVehicleGunnersText = gunnersText;
				m_wVehicleGunnersValue.SetText(gunnersText);
			}

			bool showPassengers = false;
			int passOccupied = -1;
			int passTotal = -1;
			if (extended && !isDestroyed && compartmentManager && m_wVehiclePassengersValue)
			{
				array<BaseCompartmentSlot> compartments = {};
				compartmentManager.GetCompartmentsOfType(compartments, ECompartmentType.CARGO);
				passTotal = compartments.Count();
				if (passTotal > 0)
				{
					passOccupied = 0;
					foreach (BaseCompartmentSlot compartment : compartments)
					{
						if (compartment && compartment.GetOccupant())
							passOccupied++;
					}
					showPassengers = true;
				}
			}
			int passVisInt = 0;
			if (showPassengers)
				passVisInt = 1;
			if (m_wVehiclePassengersRow && m_iLastVehiclePassVisible != passVisInt)
			{
				m_iLastVehiclePassVisible = passVisInt;
				m_wVehiclePassengersRow.SetVisible(showPassengers);
			}
			if (showPassengers && m_wVehiclePassengersValue && (passOccupied != m_iLastVehiclePassOccupied || passTotal != m_iLastVehiclePassTotal))
			{
				m_iLastVehiclePassOccupied = passOccupied;
				m_iLastVehiclePassTotal = passTotal;
				m_wVehiclePassengersValue.SetTextFormat("#AR-Editor_TooltipDetail_CompartmentFill", passOccupied, passTotal);
			}
		}

		if (!m_wVehicleTooltip.IsVisible())
			m_wVehicleTooltip.SetVisible(true);
		PositionVehicleTooltip_C(iconScreenPos);
	}

	//------------------------------------------------------------------------------------------------
	protected void ApplyVehiclePartIcon_C(Widget wrap, ImageWidget icon, int newState, inout int cachedState)
	{
		if (newState == cachedState)
			return;

		cachedState = newState;
		if (wrap)
			wrap.SetVisible(newState > 0);
		if (!icon || newState <= 0)
			return;

		if (newState >= 2)
			icon.SetColor(Color.FromRGBA(217, 56, 46, 255));
		else
			icon.SetColor(Color.FromRGBA(226, 167, 65, 255));
	}

	//------------------------------------------------------------------------------------------------
	protected void UpdateVehicleParts_C(Vehicle vehicle, DamageManagerComponent damageManager, bool isDestroyed)
	{
		if (!m_wVehiclePartsRow)
			return;

		int engineState = 0;
		int gearboxState = 0;
		int wheelsState = 0;
		int fuelState = 0;
		int rotorMainState = 0;
		int rotorRearState = 0;
		int fireState = 0;

		if (!isDestroyed && vehicle && damageManager)
		{
			bool isHeli = SCR_HelicopterControllerComponent.Cast(vehicle.FindComponent(SCR_HelicopterControllerComponent)) != null;
			int isHeliInt = 0;
			if (isHeli)
				isHeliInt = 1;
			if (m_wVehiclePartGearbox && m_iLastVehicleGearboxHeli != isHeliInt)
			{
				m_iLastVehicleGearboxHeli = isHeliInt;
				if (isHeli)
					m_wVehiclePartGearbox.LoadImageFromSet(0, VEHICLE_WRAPPER_IMAGESET, "veh_gearbox_helicopter");
				else
					m_wVehiclePartGearbox.LoadImageFromSet(0, VEHICLE_WRAPPER_IMAGESET, "veh_gearbox");
			}

			if (damageManager.IsDamagedOverTime(EDamageType.FIRE))
				fireState = 2;

			SCR_VehicleDamageManagerComponent vehDmgMgr = SCR_VehicleDamageManagerComponent.Cast(damageManager);
			if (vehDmgMgr && (vehDmgMgr.m_eVehicleFireState != SCR_ESecondaryExplosionScale.NONE || vehDmgMgr.m_eFuelTankFireState != SCR_ESecondaryExplosionScale.NONE || vehDmgMgr.m_eSuppliesFireState != SCR_ESecondaryExplosionScale.NONE))
				fireState = 2;

			CarControllerComponent carCtrl = CarControllerComponent.Cast(vehicle.FindComponent(CarControllerComponent));
			if (carCtrl && carCtrl.GetEngineDrowned())
				engineState = 2;

			array<HitZone> hitZones = {};
			damageManager.GetAllHitZonesInHierarchy(hitZones);
			foreach (HitZone hz : hitZones)
			{
				if (!hz)
					continue;

				SCR_WheelHitZone wheelHZ = SCR_WheelHitZone.Cast(hz);
				if (wheelHZ && wheelHZ.GetWheelIndex() < 0)
					continue;

				int hzState = 0;
				if (hz.GetDamageOverTime(EDamageType.FIRE) > 0)
				{
					hzState = 2;
					fireState = 2;
				}
				else
				{
					EDamageState dmgState = hz.GetDamageState();
					if (dmgState == EDamageState.DESTROYED)
						hzState = 2;
					else if (dmgState > EDamageState.DESTROYED)
						hzState = 1;
				}

				if (hzState == 0)
					continue;

				EHitZoneGroup group = EHitZoneGroup.VIRTUAL;
				SCR_HitZone scrHZ = SCR_HitZone.Cast(hz);
				if (scrHZ)
					group = scrHZ.GetHitZoneGroup();

				if (SCR_EngineHitZone.Cast(hz) || group == EVehicleHitZoneGroup.ENGINE)
				{
					if (hzState > engineState)
						engineState = hzState;
				}
				else if (SCR_GearboxHitZone.Cast(hz) || group == EVehicleHitZoneGroup.DRIVE_TRAIN)
				{
					if (hzState > gearboxState)
						gearboxState = hzState;
				}
				else if (wheelHZ || group == EVehicleHitZoneGroup.WHEELS)
				{
					if (hzState > wheelsState)
						wheelsState = hzState;
				}
				else if (SCR_FuelHitZone.Cast(hz) || group == EVehicleHitZoneGroup.FUEL_TANKS)
				{
					if (hzState > fuelState)
						fuelState = hzState;
				}
				else if (group == EVehicleHitZoneGroup.TAIL_ROTOR)
				{
					if (hzState > rotorRearState)
						rotorRearState = hzState;
				}
				else if (SCR_RotorHitZone.Cast(hz) || group == EVehicleHitZoneGroup.ROTOR_ASSEMBLY)
				{
					if (hzState > rotorMainState)
						rotorMainState = hzState;
				}
			}
		}

		bool showRow = (engineState > 0) || (gearboxState > 0) || (wheelsState > 0) || (fuelState > 0) || (rotorMainState > 0) || (rotorRearState > 0) || (fireState > 0);
		int showRowInt = 0;
		if (showRow)
			showRowInt = 1;

		if (m_iLastVehiclePartsVisible != showRowInt)
		{
			m_iLastVehiclePartsVisible = showRowInt;
			m_wVehiclePartsRow.SetVisible(showRow);
		}

		ApplyVehiclePartIcon_C(m_wVehiclePartEngineWrap, m_wVehiclePartEngine, engineState, m_iLastVehiclePartEngine);
		ApplyVehiclePartIcon_C(m_wVehiclePartGearboxWrap, m_wVehiclePartGearbox, gearboxState, m_iLastVehiclePartGearbox);
		ApplyVehiclePartIcon_C(m_wVehiclePartWheelsWrap, m_wVehiclePartWheels, wheelsState, m_iLastVehiclePartWheels);
		ApplyVehiclePartIcon_C(m_wVehiclePartFuelWrap, m_wVehiclePartFuel, fuelState, m_iLastVehiclePartFuel);
		ApplyVehiclePartIcon_C(m_wVehiclePartRotorMainWrap, m_wVehiclePartRotorMain, rotorMainState, m_iLastVehiclePartRotorMain);
		ApplyVehiclePartIcon_C(m_wVehiclePartRotorRearWrap, m_wVehiclePartRotorRear, rotorRearState, m_iLastVehiclePartRotorRear);
		ApplyVehiclePartIcon_C(m_wVehiclePartFireWrap, m_wVehiclePartFire, fireState, m_iLastVehiclePartFire);
	}

	//------------------------------------------------------------------------------------------------
	//! Joins occupant names (one per slot) for a compartment type. Returns
	//! false when the vehicle has no compartments of the type.
	protected bool GetVehicleCompartmentText_C(SCR_BaseCompartmentManagerComponent compartmentManager, ECompartmentType type, out string text)
	{
		text = string.Empty;
		if (!compartmentManager)
			return false;

		array<BaseCompartmentSlot> compartments = {};
		compartmentManager.GetCompartmentsOfType(compartments, type);
		if (compartments.IsEmpty())
			return false;

		PlayerManager playerManager = GetGame().GetPlayerManager();
		bool hasOccupant = false;

		foreach (BaseCompartmentSlot compartment : compartments)
		{
			if (!text.IsEmpty())
				text += "\n";

			IEntity occupant = compartment.GetOccupant();
			if (!occupant)
			{
				text += WidgetManager.Translate("#AR-Editor_TooltipDetail_Compartment_Empty");
				continue;
			}

			SCR_EditableEntityComponent editable = SCR_EditableEntityComponent.GetEditableEntity(occupant);
			if (!editable)
			{
				text += WidgetManager.Translate("#AR-Editor_TooltipDetail_Compartment_Empty");
				continue;
			}

			hasOccupant = true;
			int playerId = editable.GetPlayerID();
			if (playerId <= 0 || !playerManager)
			{
				text += editable.GetDisplayName();
				continue;
			}

			string playerName;
			SCR_PlayerNamesFilterCache namesCache = SCR_PlayerNamesFilterCache.GetInstance();
			if (namesCache)
				playerName = namesCache.GetPlayerDisplayName(playerId);

			if (!playerName.IsEmpty())
				text += WidgetManager.Translate("#AR-Editor_TooltipDetail_Compartment_Player", playerName);
			else
				text += editable.GetDisplayName();
		}

		if (!hasOccupant)
			text = "#AR-Editor_TooltipDetail_Compartment_Empty";

		return true;
	}

	//------------------------------------------------------------------------------------------------
	protected void SyncVehicleIcons_C()
	{
		if (!m_wIconsFrame)
			return;

		float now = GetGame().GetWorld().GetWorldTime();
		if (now - m_fVehicleIconSyncTime < 500.0)
			return;
		m_fVehicleIconSyncTime = now;

		map<RplId, Vehicle> vehicles = new map<RplId, Vehicle>();
		foreach (Vehicle vehicle : Vehicle.m_aVehicles_PS)
		{
			if (!vehicle)
				continue;

			RplId vehicleId = Replication.FindItemId(vehicle);
			if (vehicleId == RplId.Invalid())
				continue;

			vehicles.Insert(vehicleId, vehicle);
		}

		array<RplId> staleIds = {};
		foreach (RplId vehicleId, PS_SpectatorLabelIconVehicle icon : m_mVehicleIcons)
		{
			if (!vehicles.Contains(vehicleId))
				staleIds.Insert(vehicleId);
		}

		foreach (RplId staleId : staleIds)
		{
			PS_SpectatorLabelIconVehicle staleIcon = m_mVehicleIcons.Get(staleId);
			if (staleIcon)
				staleIcon.RemoveVehicleLabel_C();
			m_mVehicleIcons.Remove(staleId);
		}

		WorkspaceWidget workspace = GetGame().GetWorkspace();
		if (!workspace)
			return;

		foreach (RplId vehicleId, Vehicle vehicle : vehicles)
		{
			if (m_mVehicleIcons.Contains(vehicleId))
			{
				PS_SpectatorLabelIconVehicle existingIcon = m_mVehicleIcons.Get(vehicleId);
				Widget existingRoot;
				if (existingIcon)
					existingRoot = existingIcon.GetVehicleLabelRoot_C();
				if (existingRoot && existingRoot.GetParent() == m_wIconsFrame)
					continue;

				if (existingIcon)
					existingIcon.RemoveVehicleLabel_C();
				m_mVehicleIcons.Remove(vehicleId);
			}

			Widget root = workspace.CreateWidgets(VEHICLE_ICON_LAYOUT, m_wIconsFrame);
			if (!root)
				continue;

			PS_SpectatorLabelIconVehicle icon = PS_SpectatorLabelIconVehicle.Cast(root.FindHandler(PS_SpectatorLabelIconVehicle));
			if (!icon)
			{
				root.RemoveFromHierarchy();
				continue;
			}

			icon.SetVehicle_C(vehicle, null);
			m_mVehicleIcons.Insert(vehicleId, icon);
		}
	}

	//------------------------------------------------------------------------------------------------
	protected void UpdateVehicleIcons_C()
	{
		if (!PS_SpectatorSettings.Get().ShowVehicleIcons)
			return;

		PS_GameModeCoop gameModeCoop = PS_GameModeCoop.Cast(GetGame().GetGameMode());
		bool factionLock = gameModeCoop && gameModeCoop.GetSpectatorFactionLock() && !PS_FirstPersonAccess.IsPrivilegedLocal();

		FactionKey ownFactionKey;
		if (factionLock)
		{
			PS_PlayableManager playableManager = PS_PlayableManager.GetInstance();
			int localPlayerId = SCR_PlayerController.GetLocalPlayerId();
			if (playableManager && localPlayerId > 0)
			{
				ownFactionKey = playableManager.GetSlotFactionForPlayer(localPlayerId);
				if (ownFactionKey.IsEmpty())
					ownFactionKey = playableManager.GetPlayerFactionKeyRemembered(localPlayerId);
			}
			if (ownFactionKey.IsEmpty())
				factionLock = false;
		}

		foreach (RplId vehicleId, PS_SpectatorLabelIconVehicle icon : m_mVehicleIcons)
		{
			if (!icon)
				continue;

			bool hiddenByLock = icon.EvaluateHiddenByLock_C(ownFactionKey, factionLock);
			icon.SetHiddenByLock_C(hiddenByLock);
			if (!hiddenByLock)
				icon.Update();
		}

		UpdateVehicleTooltip_C();
	}

	//------------------------------------------------------------------------------------------------
	protected void PositionVehicleTooltip_C(vector iconScreenPos)
	{
		WorkspaceWidget ws = GetGame().GetWorkspace();
		if (!ws || !m_wVehicleTooltip)
			return;

		float rawW, rawH;
		m_wVehicleTooltip.GetScreenSize(rawW, rawH);
		float cardW = ws.DPIUnscale(rawW);
		float cardH = ws.DPIUnscale(rawH);
		if (cardW <= 0)
			cardW = 230.0;
		if (cardH <= 0)
			cardH = 180.0;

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

		if (!m_bHasVehicleTooltipPos || Math.AbsFloat(posX - m_fLastVehicleTooltipX) > 1.0 || Math.AbsFloat(posY - m_fLastVehicleTooltipY) > 1.0)
		{
			m_fLastVehicleTooltipX = posX;
			m_fLastVehicleTooltipY = posY;
			m_bHasVehicleTooltipPos = true;
			FrameSlot.SetPos(m_wVehicleTooltip, posX, posY);
		}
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

		if (!m_bHasStatusTooltipPos || Math.AbsFloat(posX - m_fLastStatusTooltipX) > 1.0 || Math.AbsFloat(posY - m_fLastStatusTooltipY) > 1.0)
		{
			m_fLastStatusTooltipX = posX;
			m_fLastStatusTooltipY = posY;
			m_bHasStatusTooltipPos = true;
			FrameSlot.SetPos(m_wStatusTooltip, posX, posY);
		}
	}
}
