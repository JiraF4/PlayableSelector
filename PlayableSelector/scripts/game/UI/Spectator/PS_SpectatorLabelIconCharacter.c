class PS_SpectatorLabelIconCharacter : PS_SpectatorLabelIcon
{
	protected bool m_bDead = false;
	protected bool m_bWounded = false;
	// Per-frame write-skip caches: UpdateLabel runs every frame for every label, so only push to the widget when
	// the value actually changed. Self-correcting (always recomputed from live state) => reconnect-safe: a label
	// reused for a new/reconnected player re-pushes on the first frame the value differs.
	protected string m_sLastLabelText;
	protected int m_iLastIconsVisible = -1;
	protected SCR_ChimeraCharacter m_eChimeraCharacter;
	protected SCR_CharacterControllerComponent m_ControllerComponent;
	protected PS_PlayableComponent m_cPlayableComponent;
	protected SCR_EditableCharacterComponent m_EditableCharacterComponent;
	
	protected ImageWidget m_wSpectatorLabelIconBackground;
	protected ImageWidget m_wSpectatorLabelIconCircle;
	protected ImageWidget m_wSpectatorLabelIconWounded;
	protected ImageWidget m_wSpectatorLabelIconCircleSmall;
	protected OverlayWidget m_wOverlayCircle;
	
	protected ResourceName m_rIconImageSet = "{F3A9B47F55BE8D2B}UI/Textures/Icons/PS_Atlas_x64.imageset";
	protected PS_PlayableManager m_PlayableManager;
	
	protected static const float MAP_NAME_CACHE_PERIOD_MS = 500.0;

	protected PS_SpectatorLabel m_CachedSpectatorLabel;
	protected string m_sCachedMapPlayerName;
	protected float m_fCachedMapLabelOpacity = 0.5;
	protected float m_fMapNameCacheTime = -1000.0;
	protected bool m_bHasMapNameCache;

	protected ref Color m_cDeadColor = Color.Gray;
	
	protected PS_EventHandlerComponent m_LabelEventHandler;
	
	protected float m_fClickIgnoreTime;
	
	override void HandlerAttached(Widget w)
	{
		m_wSpectatorLabelIconBackground = ImageWidget.Cast(w.FindAnyWidget("SpectatorLabelIconBackground"));
		m_wSpectatorLabelIconCircle = ImageWidget.Cast(w.FindAnyWidget("SpectatorLabelIconCircle"));
		m_wSpectatorLabelIconWounded = ImageWidget.Cast(w.FindAnyWidget("SpectatorLabelIconWounded"));
		m_wSpectatorLabelIconCircleSmall = ImageWidget.Cast(w.FindAnyWidget("SpectatorLabelIconCircleSmall"));
		m_wOverlayCircle = OverlayWidget.Cast(w.FindAnyWidget("OverlayCircle"));
		
		m_PlayableManager = PS_PlayableManager.GetInstance();
		
		super.HandlerAttached(w);
		
		if (m_wLabelButton)
		{
			m_LabelEventHandler = PS_EventHandlerComponent.Cast(m_wLabelButton.FindHandler(PS_EventHandlerComponent));
			if (m_LabelEventHandler)
			{
				m_LabelEventHandler.GetOnDoubleClick().Insert(AttachCamera);
				m_LabelEventHandler.GetOnClick().Insert(LookCamera);
			}
		}
	}

	override void HandlerDeattached(Widget w)
	{
		if (GetGame() && GetGame().GetCallqueue())
			GetGame().GetCallqueue().Remove(LateLook);
		if (m_LabelEventHandler)
		{
			m_LabelEventHandler.GetOnDoubleClick().Remove(AttachCamera);
			m_LabelEventHandler.GetOnClick().Remove(LookCamera);
		}
		super.HandlerDeattached(w);
	}
	
	void LookCamera(Widget w, int x, int y, int button)
	{
		GetGame().GetCallqueue().CallLater(LateLook, 50, false, w, x, y, button);
	}
	
	void LateLook(Widget w, int x, int y, int button)
	{
		if (m_fClickIgnoreTime > GetGame().GetWorld().GetWorldTime())
		{
			return;
		}
		
		PS_AttachManualCameraObserverComponent attachComponent = PS_AttachManualCameraObserverComponent.s_Instance;
		if (!attachComponent)
			return;
		
		PS_SpectatorMenu spectatorMenu = PS_SpectatorMenu.Cast(GetGame().GetMenuManager().GetTopMenu());
		if (!spectatorMenu)
			return;
		
		if (button == 1)
		{
			spectatorMenu.SetLookTarget(this);
		}
		
		if (button == 0)
		{
			if (attachComponent.GetTarget() != m_eChimeraCharacter)
			{
				attachComponent.AttachTo(m_eChimeraCharacter);
			}
			else
				attachComponent.Detach();
		}
	}
	
	void AttachCamera(Widget w, int x, int y, int button)
	{
		m_fClickIgnoreTime = GetGame().GetWorld().GetWorldTime() + 400;
		
		PS_AttachManualCameraObserverComponent attachComponent = PS_AttachManualCameraObserverComponent.s_Instance;
		if (!attachComponent)
			return;
		
		PS_SpectatorMenu spectatorMenu = PS_SpectatorMenu.Cast(GetGame().GetMenuManager().GetTopMenu());
		if (!spectatorMenu)
			return;
		
		if (button == 1)
		{
			spectatorMenu.SetLookTarget(null);
			attachComponent.Detach();
			
			spectatorMenu.RequestFirstPersonView(m_eChimeraCharacter, true);
		}
		
		if (button == 0)
		{
			if (attachComponent.GetTarget() != m_eChimeraCharacter)
			{
				SCR_TeleportToCursorManualCameraComponent teleportToCursorManualCameraComponent = SCR_TeleportToCursorManualCameraComponent.s_PS_Instance;
				if (teleportToCursorManualCameraComponent)
				{
					teleportToCursorManualCameraComponent.TeleportCamera(m_eChimeraCharacter.GetOrigin(), false, false, false, false, 2);
				}
				attachComponent.AttachTo(m_eChimeraCharacter);
			}
			else
				attachComponent.Detach();
		}
	}
	
	// --------------------------------------------------------------------------------------------------------------------------------
	override bool OnMouseEnter(Widget w, int x, int y)
	{
		bool res = super.OnMouseEnter(w, x, y);
		if (IsStatusTooltipEligible_C() && PS_SpectatorMenu.s_SpectatorMenu)
			PS_SpectatorMenu.s_SpectatorMenu.ShowStatusTooltip_C(this);
		return res;
	}

	override bool OnMouseLeave(Widget w, Widget enterW, int x, int y)
	{
		bool res = super.OnMouseLeave(w, enterW, x, y);
		if (PS_SpectatorMenu.s_SpectatorMenu)
			PS_SpectatorMenu.s_SpectatorMenu.ClearStatusTooltip_C(this);
		return res;
	}

	override bool IsStatusTooltipEligible_C()
	{
		if (!super.IsStatusTooltipEligible_C())
			return false;

		if (!m_eChimeraCharacter)
			return false;

		if (m_wOverlayCircle && !m_wOverlayCircle.IsVisible())
			return false;

		PS_GameModeCoop gameModeCoop = PS_GameModeCoop.Cast(GetGame().GetGameMode());
		if (gameModeCoop && gameModeCoop.GetSpectatorFactionLock() && !gameModeCoop.GetSpectatorFirstPersonLock())
		{
			if (!m_cPlayableComponent || !m_PlayableManager)
				return false;
			PlayerController pc = GetGame().GetPlayerController();
			if (!pc)
				return false;
			if (m_cPlayableComponent.GetFactionKey() != m_PlayableManager.GetPlayerFactionKeyRemembered(pc.GetPlayerId()))
				return false;
		}

		return true;
	}

	SCR_ChimeraCharacter GetCharacter_C()
	{
		return m_eChimeraCharacter;
	}

	SCR_CharacterControllerComponent GetControllerComponent_C()
	{
		return m_ControllerComponent;
	}

	SCR_EditableCharacterComponent GetEditableCharacterComponent_C()
	{
		return m_EditableCharacterComponent;
	}

	string GetStatusPlayerName_C()
	{
		if (!m_sLastLabelText.IsEmpty())
			return m_sLastLabelText;

		if (m_cPlayableComponent && m_PlayableManager)
		{
			int playerId = m_PlayableManager.GetPlayerByPlayableRemembered(m_cPlayableComponent.GetRplId());
			if (playerId <= 0)
				playerId = m_PlayableManager.GetPlayerByPlayable(m_cPlayableComponent.GetRplId());
			if (playerId <= 0 && m_eChimeraCharacter)
			{
				PlayerManager pm = GetGame().GetPlayerManager();
				if (pm)
					playerId = pm.GetPlayerIdFromControlledEntity(m_eChimeraCharacter);
			}
			string name;
			if (playerId > 0)
				name = m_PlayableManager.GetPlayerName(playerId);
			if (name.IsEmpty())
				name = m_cPlayableComponent.GetName();
			if (!name.IsEmpty())
				return name;
		}

		if (m_EditableCharacterComponent)
		{
			SCR_UIInfo uiInfo = m_EditableCharacterComponent.GetInfo();
			if (uiInfo)
				return uiInfo.GetName();
		}

		return string.Empty;
	}

	override void SetEntity(IEntity entity, string boneName)
	{
		if (PS_SpectatorMenu.s_SpectatorMenu)
			PS_SpectatorMenu.s_SpectatorMenu.ClearStatusTooltip_C(this);

		super.SetEntity(entity, boneName);
		m_eChimeraCharacter = SCR_ChimeraCharacter.Cast(entity);
		m_cPlayableComponent = null;
		m_ControllerComponent = null;
		m_EditableCharacterComponent = null;
		m_CachedSpectatorLabel = null;
		m_sCachedMapPlayerName = string.Empty;
		m_fCachedMapLabelOpacity = 0.5;
		m_fMapNameCacheTime = -1000.0;
		m_bHasMapNameCache = false;
		m_bDead = false;
		m_bWounded = false;
		m_iLastIconsVisible = -1;
		m_sLastLabelText = string.Empty;
		if (m_wRoot)
			m_wRoot.SetOpacity(1.0);
		if (!m_eChimeraCharacter)
			return;

		m_cPlayableComponent = PS_PlayableComponent.Cast(m_eChimeraCharacter.FindComponent(PS_PlayableComponent));
		m_ControllerComponent = SCR_CharacterControllerComponent.Cast(m_eChimeraCharacter.FindComponent(SCR_CharacterControllerComponent));
		m_EditableCharacterComponent = SCR_EditableCharacterComponent.Cast(m_eChimeraCharacter.FindComponent(SCR_EditableCharacterComponent));
		m_CachedSpectatorLabel = PS_SpectatorLabel.Cast(m_eChimeraCharacter.FindComponent(PS_SpectatorLabel));
		
		PS_GameModeCoop gameModeCoop = PS_GameModeCoop.Cast(GetGame().GetGameMode());
		if (gameModeCoop && gameModeCoop.GetSpectatorFactionLock())
		{
			PlayerController pc = GetGame().GetPlayerController();
			if (m_cPlayableComponent && m_PlayableManager && pc)
			{
				if (m_cPlayableComponent.GetFactionKey() != m_PlayableManager.GetPlayerFactionKeyRemembered(pc.GetPlayerId()))
				{
					SetRootVisible_C(false);
					return;
				}
			}
		}
		
		SCR_Faction faction = SCR_Faction.Cast(m_eChimeraCharacter.GetFaction());
		if (faction)
		{
			m_wSpectatorLabelIcon.SetColor(faction.GetOutlineFactionColor());
			m_wSpectatorLabelIconBackground.SetColor(faction.GetFactionColor());
			m_wSpectatorLabelIconCircle.SetColor(faction.GetOutlineFactionColor());
			m_wSpectatorLabelIconCircleSmall.SetColor(faction.GetFactionColor());
			
			m_cDeadColor = PS_ColorHelper.DesaturateColor(faction.GetFactionColor(), 0.75);
			m_cDeadColor = PS_ColorHelper.ChangeLightColor(m_cDeadColor, 0.9);
		}
		
		if (m_EditableCharacterComponent)
		{
			SCR_UIInfo uiInfo = m_EditableCharacterComponent.GetInfo();
			if (uiInfo)
				uiInfo.SetIconTo(m_wSpectatorLabelIcon);
		}
	}
	
	override void UpdateLabel()
	{
		if (m_cPlayableComponent)
		{
			// RichTextWidget inside a SizeToContent container skips layout/mesh rebuild while hidden in hierarchy;
			// resetting the cache when hidden forces SetText to re-apply once the spectator UI is shown again.
			if (!m_wSpectatorLabelText || !m_wSpectatorLabelText.IsVisibleInHierarchy())
			{
				m_sLastLabelText = "";
			}
			else
			{
				int playerId = m_PlayableManager.GetPlayerByPlayableRemembered(m_cPlayableComponent.GetRplId());
				// Fallback: if the RplId was never registered (e.g. clone-and-teleport from unstuck mod),
				// try the LIVE mapping, then resolve from the entity's network owner.
				if (playerId <= 0)
					playerId = m_PlayableManager.GetPlayerByPlayable(m_cPlayableComponent.GetRplId());
				if (playerId <= 0 && m_eChimeraCharacter)
				{
					int ownerId = GetGame().GetPlayerManager().GetPlayerIdFromControlledEntity(m_eChimeraCharacter);
					if (ownerId > 0)
						playerId = ownerId;
				}
				string newText;
				if (playerId > 0)
					newText = m_PlayableManager.GetPlayerName(playerId);
				if (newText == "")
					newText = m_cPlayableComponent.GetName();
				// Only touch the widget when the text actually changed (was an unconditional SetText every frame).
				if (newText != m_sLastLabelText)
				{
					m_wSpectatorLabelText.SetText(newText);
					m_sLastLabelText = newText;
				}
			}
		}

		// Only flip icon visibility on change (was 3x SetVisible every frame).
		int showIcons;
		if (m_fDistanceToIcon > 120 && !m_bSelected)
			showIcons = 0;
		else
			showIcons = 1;
		if (showIcons != m_iLastIconsVisible)
		{
			m_iLastIconsVisible = showIcons;
			bool iconsVisible = showIcons == 1;
			m_wOverlayCircle.SetVisible(iconsVisible);
			m_wSpectatorLabelIcon.SetVisible(iconsVisible);
			m_wSpectatorLabelIconSelected.SetVisible(iconsVisible);
		}
		
		if (!m_bDead && m_ControllerComponent)
		{
			if (!m_bWounded && m_ControllerComponent.IsUnconscious()) {
				//m_wSpectatorLabelIcon.LoadImageFromSet(0, m_rIconImageSet, "Wounded");
				m_wSpectatorLabelIconWounded.SetVisible(true);
				m_bWounded = true;
			}
			if (m_bWounded && !m_ControllerComponent.IsUnconscious()) {
				if (m_EditableCharacterComponent)
				{
					SCR_UIInfo uiInfo = m_EditableCharacterComponent.GetInfo();
					if (uiInfo)
						uiInfo.SetIconTo(m_wSpectatorLabelIcon);
				}
				m_wSpectatorLabelIconWounded.SetVisible(false);
				m_bWounded = false;
			}
			
			if (m_ControllerComponent.IsDead()) {
				//m_wSpectatorLabelIcon.LoadImageFromSet(0, m_rIconImageSet, "Dead");
				m_wSpectatorLabelIcon.SetOpacity(0.9);
				m_wSpectatorLabelBackground.SetOpacity(0.9);
				m_wSpectatorLabelIconBackground.SetColor(m_cDeadColor);
				m_wSpectatorLabelIconCircleSmall.SetColor(m_cDeadColor);
				m_wSpectatorLabelIconBackground.SetOpacity(0.2);
				m_wSpectatorLabelIconWounded.SetVisible(false);
				//m_wSpectatorLabelIconCircleSmall.SetColor(Color.Gray);
				m_wSpectatorLabelIconCircleSmall.SetOpacity(0.95);
				if (m_wRoot)
					m_wRoot.SetOpacity(0.6);
				m_bDead = true;
			}
		}
	}

	protected PS_SpectatorMapMarkerComponent ResolveMapMarker()
	{
		if (!m_eChimeraCharacter)
			return null;

		if (!m_CachedSpectatorLabel)
			m_CachedSpectatorLabel = PS_SpectatorLabel.Cast(m_eChimeraCharacter.FindComponent(PS_SpectatorLabel));
		if (!m_CachedSpectatorLabel)
			return null;

		return m_CachedSpectatorLabel.GetMapMarkerComponent();
	}

	protected void RefreshMapNameCache_C()
	{
		string resolvedName;
		bool hasAssigned = false;

		if (m_cPlayableComponent && m_PlayableManager)
		{
			int playerId = m_PlayableManager.GetPlayerByPlayableRemembered(m_cPlayableComponent.GetRplId());
			if (playerId <= 0)
				playerId = m_PlayableManager.GetPlayerByPlayable(m_cPlayableComponent.GetRplId());
			if (playerId <= 0 && m_eChimeraCharacter)
			{
				PlayerManager pm = GetGame().GetPlayerManager();
				if (pm)
					playerId = pm.GetPlayerIdFromControlledEntity(m_eChimeraCharacter);
			}

			if (playerId > 0)
			{
				hasAssigned = true;
				resolvedName = m_PlayableManager.GetPlayerName(playerId);
			}
			if (resolvedName.IsEmpty())
				resolvedName = m_cPlayableComponent.GetName();
		}

		if (!hasAssigned && m_eChimeraCharacter)
		{
			PlayerManager pm = GetGame().GetPlayerManager();
			if (pm && pm.GetPlayerIdFromControlledEntity(m_eChimeraCharacter) > 0)
				hasAssigned = true;
		}

		if (resolvedName.IsEmpty() && m_EditableCharacterComponent)
		{
			SCR_UIInfo uiInfo = m_EditableCharacterComponent.GetInfo();
			if (uiInfo)
				resolvedName = uiInfo.GetName();
		}

		m_sCachedMapPlayerName = resolvedName;
		if (hasAssigned)
			m_fCachedMapLabelOpacity = 1.0;
		else
			m_fCachedMapLabelOpacity = 0.5;
	}

	// zoomThreshold is in screen pixels per meter (SCR_MapEntity.GetCurrentZoom()
	// spans roughly screenHeight/mapSize .. 20); names appear only when zoomed
	// in past it, matching the RR player-label threshold.
	// The name lives inside the marker widget (like ReforgerReplayV2 labels),
	// so this only resolves the text and pushes it to the marker; positioning,
	// rotation-free rendering and zoom font scaling belong to the marker.
	void UpdateMapName(SCR_MapEntity mapEntity, Widget mapFrame, float zoomThreshold = 0.25, bool forceShow = false)
	{
		PS_SpectatorMapMarkerComponent marker = ResolveMapMarker();
		if (!marker)
			return;

		if (!PS_SpectatorSettings.Get().ShowMapPlayerNames)
		{
			marker.SetLabel("");
			return;
		}

		if (!mapEntity || (!forceShow && !mapEntity.IsOpen()) || !m_eChimeraCharacter)
		{
			marker.SetLabel("");
			return;
		}

		if (mapEntity.GetCurrentZoom() < zoomThreshold)
		{
			marker.SetLabel("");
			return;
		}

		if (!forceShow && m_cPlayableComponent && PS_SpectatorMenu.s_SpectatorMenu)
		{
			PS_AlivePlayerList aliveList = PS_SpectatorMenu.s_SpectatorMenu.GetAlivePlayerList();
			if (aliveList)
			{
				SCR_Faction faction = SCR_Faction.Cast(m_eChimeraCharacter.GetFaction());
				if (faction && !aliveList.IsFactionSelected(faction))
				{
					marker.SetLabel("");
					return;
				}
			}
		}

		float now = 0.0;
		BaseWorld world = GetGame().GetWorld();
		if (world)
			now = world.GetWorldTime();

		if (!m_bHasMapNameCache || now - m_fMapNameCacheTime >= MAP_NAME_CACHE_PERIOD_MS)
		{
			RefreshMapNameCache_C();
			m_fMapNameCacheTime = now;
			m_bHasMapNameCache = true;
		}

		if (m_sCachedMapPlayerName.IsEmpty())
		{
			marker.SetLabel("");
			return;
		}

		marker.SetLabel(m_sCachedMapPlayerName, m_fCachedMapLabelOpacity);
	}

	// No trailing methods needed after UpdateMapName.
}
