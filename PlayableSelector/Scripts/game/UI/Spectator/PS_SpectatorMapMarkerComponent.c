//! Spectator/GM map icon for a character or a playable vehicle. Projects a
//! world pose through SCR_MapEntity and keeps a minimum on-screen size, in
//! the style of the ReforgerReplayV2 map markers. Characters use only vanilla
//! CharacterWrapperUI quads (BG / Arrow / Outline / Medic); there is no
//! dead-body quad in the vanilla set, so the dead state only desaturates the
//! circle, drops the arrow and lowers opacity. Vehicles swap the circle quad
//! for a PS_Atlas silhouette (see SetVehicleMode), rotate it to the hull yaw
//! and drop the arrow/medic layers.
//! @note Hidden state is split into faction lock, alive-list filter and the
//! spectator ShowMapIcons setting so neither writer can resurrect a marker
//! hidden by the other.
//! @note Right-click opens the spectator context menu only when that menu
//! is on top; in the Game Master editor right-clicks stay with the vanilla
//! editor context menu. Hover is reported to the spectator menu so its
//! map-jump action does not fire under a marker.
class PS_SpectatorMapMarkerComponent : SCR_ScriptedWidgetComponent
{
	protected static const string CHARACTER_WRAPPER_UI = "{789DC92AF28E0AB1}UI/Imagesets/Characters/CharacterWrapperUI.imageset";
	protected static const float OUTLINE_PAD = 2.0;
	protected static const float CHAR_BG_SCALE = 0.80;
	protected static const float CHAR_OUTLINE_SCALE = 0.92;
	protected static const float CHAR_ARROW_SCALE = 1.32;
	protected static const float CHAR_MEDIC_SCALE = 0.68;
	protected static const float CHAR_ICON_SIZE_MAX = 22.0;
	protected static const float CHAR_ICON_SIZE_MIN = 16.0;
	protected static const float ZOOM_CURVE_MIN_PX = 0.25;
	protected static const float ZOOM_ICON_MAX_PX = 6.0;
	protected static const float ZOOM_LABEL_MAX_PX = 20.0;
	protected static const int LABEL_FONT_MIN = 10;
	protected static const int LABEL_FONT_MAX = 18;
	protected static const float LABEL_BOX_WIDTH = 220.0;
	protected static const float LABEL_BOX_HEIGHT = 24.0;
	// PS_Atlas vehicle silhouettes are drawn nose-up at rotation 0, like the
	// vanilla Arrow quad, so no offset is needed; kept as a single knob for
	// the in-game check.
	protected static const float VEHICLE_ROTATION_OFFSET = 0.0;

	protected SCR_MapEntity m_MapEntity;
	protected ImageWidget m_wMarkerShadow;
	protected ImageWidget m_wMarkerIcon;
	protected ImageWidget m_wDirectionArrowShadow;
	protected ImageWidget m_wDirectionArrowIcon;
	protected ImageWidget m_wUnconsciousOutlineShadow;
	protected ImageWidget m_wUnconsciousOutline;
	protected ImageWidget m_wUnconsciousMedicShadow;
	protected ImageWidget m_wUnconsciousMedicIcon;
	protected RichTextWidget m_wEntityNameText;

	protected float m_fEntitySize = 1.5;
	protected float m_fIconSizeMin = CHAR_ICON_SIZE_MIN;
	protected float m_fIconSizeMax = CHAR_ICON_SIZE_MAX;
	protected bool m_bDead;
	protected bool m_bUnconscious;
	protected bool m_bVehicleMode;
	protected IEntity m_Entity;
	protected ref Color m_SideColor;
	protected int m_iSideColorPacked;
	protected bool m_bHasSideColor;
	protected ref Color m_CachedDeadColor;
	protected int m_iLastAppliedTint;
	protected bool m_bHasAppliedTint;
	protected bool m_bHiddenByFactionLock;
	protected bool m_bHiddenByFilter;
	protected bool m_bHiddenBySettings;
	protected bool m_bCulled;
	protected string m_sLabel = "";
	protected bool m_bLabelInitialized;
	protected float m_fLabelOpacity = 1.0;
	protected int m_iLastFontSize = -1;

	protected bool m_bLabelBoxSized;
	protected float m_fLastLabelPosSizeX;
	protected bool m_bHasLabelPos;
	protected float m_fLastRootX;
	protected float m_fLastRootY;
	protected bool m_bHasRootPos;
	protected float m_fLastRootSizeX;
	protected float m_fLastRootSizeY;
	protected bool m_bHasRootSize;
	protected float m_fLastIconRot;
	protected bool m_bHasIconRot;
	protected float m_fLastArrowSizeX;
	protected float m_fLastArrowSizeY;
	protected bool m_bHasArrowSize;
	protected float m_fLastArrowRot;
	protected bool m_bHasArrowRot;
	protected float m_fLastUnconsciousSizeX;
	protected float m_fLastUnconsciousSizeY;
	protected bool m_bHasUnconsciousSize;

	override void HandlerAttached(Widget w)
	{
		super.HandlerAttached(w);
		m_MapEntity = SCR_MapEntity.GetMapInstance();
		m_wMarkerShadow = ImageWidget.Cast(w.FindAnyWidget("MarkerShadow"));
		m_wMarkerIcon = ImageWidget.Cast(w.FindAnyWidget("MarkerIcon"));
		m_wDirectionArrowShadow = ImageWidget.Cast(w.FindAnyWidget("DirectionArrowShadow"));
		m_wDirectionArrowIcon = ImageWidget.Cast(w.FindAnyWidget("DirectionArrowIcon"));
		m_wUnconsciousOutlineShadow = ImageWidget.Cast(w.FindAnyWidget("UnconsciousOutlineShadow"));
		m_wUnconsciousOutline = ImageWidget.Cast(w.FindAnyWidget("UnconsciousOutline"));
		m_wUnconsciousMedicShadow = ImageWidget.Cast(w.FindAnyWidget("UnconsciousMedicShadow"));
		m_wUnconsciousMedicIcon = ImageWidget.Cast(w.FindAnyWidget("UnconsciousMedicIcon"));
		m_wEntityNameText = RichTextWidget.Cast(w.FindAnyWidget("EntityNameText"));

		if (!GetGame().InPlayMode())
			return;

		if (m_wMarkerShadow)
			m_wMarkerShadow.SetFlags(WidgetFlags.IGNORE_CURSOR);
		if (m_wMarkerIcon)
			m_wMarkerIcon.SetFlags(WidgetFlags.IGNORE_CURSOR);
		if (m_wDirectionArrowShadow)
			m_wDirectionArrowShadow.SetFlags(WidgetFlags.IGNORE_CURSOR);
		if (m_wDirectionArrowIcon)
			m_wDirectionArrowIcon.SetFlags(WidgetFlags.IGNORE_CURSOR);
		if (m_wUnconsciousOutlineShadow)
		{
			m_wUnconsciousOutlineShadow.SetFlags(WidgetFlags.IGNORE_CURSOR);
			m_wUnconsciousOutlineShadow.SetVisible(false);
		}
		if (m_wUnconsciousOutline)
		{
			m_wUnconsciousOutline.SetFlags(WidgetFlags.IGNORE_CURSOR);
			m_wUnconsciousOutline.SetVisible(false);
		}
		if (m_wUnconsciousMedicShadow)
		{
			m_wUnconsciousMedicShadow.SetFlags(WidgetFlags.IGNORE_CURSOR);
			m_wUnconsciousMedicShadow.SetVisible(false);
		}
		if (m_wUnconsciousMedicIcon)
		{
			m_wUnconsciousMedicIcon.SetFlags(WidgetFlags.IGNORE_CURSOR);
			m_wUnconsciousMedicIcon.SetVisible(false);
		}
		if (m_wEntityNameText)
		{
			m_wEntityNameText.SetVisible(false);
			m_wEntityNameText.SetFlags(WidgetFlags.IGNORE_CURSOR);
		}
	}

	//! Name label inside the marker root, so it stays horizontal above the
	//! icon like in ReforgerReplayV2 instead of inheriting any ancestor
	//! transform from a separately parented widget. Empty text hides it.
	void SetLabel(string text, float opacity = 1.0)
	{
		if (!m_wEntityNameText)
			return;

		if (m_bLabelInitialized && text == m_sLabel && opacity == m_fLabelOpacity)
			return;

		m_bLabelInitialized = true;
		m_sLabel = text;
		m_fLabelOpacity = opacity;

		bool show = text != "";
		m_wEntityNameText.SetVisible(show);
		if (show)
		{
			m_wEntityNameText.SetText(text);
			m_wEntityNameText.SetOpacity(opacity);
		}
	}

	protected void UpdateLabelLayout(float sizeXD, float sizeYD, float pxPerMeter)
	{
		if (!m_wEntityNameText || !m_wEntityNameText.IsVisible())
			return;

		float t = ComputeZoomT(pxPerMeter, ZOOM_LABEL_MAX_PX);

		int fontSize = Math.Round(Math.Lerp(LABEL_FONT_MIN, LABEL_FONT_MAX, t));
		if (fontSize != m_iLastFontSize)
		{
			m_iLastFontSize = fontSize;
			m_wEntityNameText.SetExactFontSize(fontSize);
		}

		if (!m_bLabelBoxSized)
		{
			m_bLabelBoxSized = true;
			FrameSlot.SetSize(m_wEntityNameText, LABEL_BOX_WIDTH, LABEL_BOX_HEIGHT);
		}

		if (!m_bHasLabelPos || Math.AbsFloat(sizeXD - m_fLastLabelPosSizeX) >= 0.1)
		{
			m_fLastLabelPosSizeX = sizeXD;
			m_bHasLabelPos = true;
			FrameSlot.SetPos(m_wEntityNameText, (sizeXD - LABEL_BOX_WIDTH) * 0.5, -LABEL_BOX_HEIGHT - 2.0);
		}
	}

	void SetEntitySize(float metres)
	{
		m_fEntitySize = metres;
	}

	void SetEntity(IEntity entity)
	{
		m_Entity = entity;
	}

	IEntity GetMarkerEntity()
	{
		return m_Entity;
	}

	Widget GetMarkerRoot()
	{
		return m_wRoot;
	}

	void SetIconSizeRange(float minSize, float maxSize)
	{
		m_fIconSizeMin = minSize;
		m_fIconSizeMax = maxSize;
	}

	//! Vehicle mode: single rotated silhouette, no arrow or unconscious layers.
	void SetVehicleMode(bool vehicle)
	{
		if (m_bVehicleMode == vehicle)
			return;

		m_bVehicleMode = vehicle;
		m_bHasRootSize = false;
		m_bHasIconRot = false;
		m_bHasArrowSize = false;
		m_bHasArrowRot = false;
		m_bHasUnconsciousSize = false;
		if (!vehicle)
			return;

		m_bUnconscious = false;
		if (m_wDirectionArrowShadow)
			m_wDirectionArrowShadow.SetVisible(false);
		if (m_wDirectionArrowIcon)
			m_wDirectionArrowIcon.SetVisible(false);
		UpdateUnconsciousOverlays();
	}

	void SetMarkerQuad(ResourceName imageset, string quad)
	{
		if (m_wMarkerShadow)
			m_wMarkerShadow.LoadImageFromSet(0, imageset, quad);
		if (m_wMarkerIcon)
			m_wMarkerIcon.LoadImageFromSet(0, imageset, quad);
	}

	override bool OnMouseEnter(Widget w, int x, int y)
	{
		if (PS_SpectatorMenu.s_SpectatorMenu && m_Entity)
			PS_SpectatorMenu.s_SpectatorMenu.SetMapMarkerHovered(m_Entity);
		return false;
	}

	override bool OnMouseLeave(Widget w, Widget enterW, int x, int y)
	{
		if (PS_SpectatorMenu.s_SpectatorMenu && m_Entity)
			PS_SpectatorMenu.s_SpectatorMenu.ClearMapMarkerHovered(m_Entity);
		return false;
	}

	// Up, not down: PS_ContextMenu closes itself on MouseRight DOWN, so a
	// menu opened on the down event could be closed by its own opening click.
	override bool OnMouseButtonUp(Widget w, int x, int y, int button)
	{
		if (button != 1 || !m_Entity)
			return false;

		return OpenEntityContext();
	}

	protected bool OpenEntityContext()
	{
		PS_SpectatorMenu menu = PS_SpectatorMenu.s_SpectatorMenu;
		MenuBase topMenu = GetGame().GetMenuManager().GetTopMenu();

		if (menu && topMenu == menu)
		{
			SCR_ChimeraCharacter character = SCR_ChimeraCharacter.Cast(m_Entity);
			if (character)
			{
				menu.OpenContext(character);
				return true;
			}

			Vehicle vehicle = Vehicle.Cast(m_Entity);
			if (vehicle)
			{
				menu.OpenVehicleContext(vehicle);
				return true;
			}

			return false;
		}

		// In the Game Master editor the vanilla editor context menu handles
		// right-clicks (including moving the camera); the spectator PS
		// context menu must not leak into that map.
		return false;
	}


	void SetMarkerColor(Color color)
	{
		if (!color)
			return;

		int packed = color.PackToInt();
		if (m_bHasSideColor && packed == m_iSideColorPacked)
			return;

		m_SideColor = color;
		m_iSideColorPacked = packed;
		m_bHasSideColor = true;
		m_CachedDeadColor = null;
		ApplyIconTint();
	}

	protected Color GetDeadColor()
	{
		if (!m_SideColor)
			return Color.Gray;

		if (!m_CachedDeadColor)
		{
			Color deadColor = PS_ColorHelper.DesaturateColor(m_SideColor, 0.75);
			m_CachedDeadColor = PS_ColorHelper.ChangeLightColor(deadColor, 0.9);
		}
		return m_CachedDeadColor;
	}

	protected void ApplyIconTint()
	{
		if (!m_SideColor)
			return;

		Color tint = m_SideColor;
		if (m_bDead)
			tint = GetDeadColor();

		int packedTint = tint.PackToInt();
		if (m_bHasAppliedTint && packedTint == m_iLastAppliedTint)
			return;

		m_iLastAppliedTint = packedTint;
		m_bHasAppliedTint = true;

		if (m_wMarkerIcon)
			m_wMarkerIcon.SetColor(tint);
		if (m_wDirectionArrowIcon)
			m_wDirectionArrowIcon.SetColor(tint);
	}

	void SetHiddenByFactionLock(bool hidden)
	{
		if (hidden == m_bHiddenByFactionLock)
			return;

		m_bHiddenByFactionLock = hidden;
		UpdateRootVisibility();
	}

	void SetHiddenByFilter(bool hidden)
	{
		if (hidden == m_bHiddenByFilter)
			return;

		m_bHiddenByFilter = hidden;
		UpdateRootVisibility();
	}

	void SetHiddenBySettings(bool hidden)
	{
		if (hidden == m_bHiddenBySettings)
			return;

		m_bHiddenBySettings = hidden;
		UpdateRootVisibility();
	}

	protected bool IsHidden()
	{
		return m_bHiddenByFactionLock || m_bHiddenByFilter || m_bHiddenBySettings;
	}

	protected void UpdateRootVisibility()
	{
		if (!m_wRoot)
			return;

		m_wRoot.SetVisible(!IsHidden() && !m_bCulled);
	}

	protected void UpdateUnconsciousOverlays()
	{
		bool show = m_bUnconscious && !m_bDead && !m_bVehicleMode;
		if (m_wUnconsciousOutlineShadow)
			m_wUnconsciousOutlineShadow.SetVisible(show);
		if (m_wUnconsciousOutline)
			m_wUnconsciousOutline.SetVisible(show);
		if (m_wUnconsciousMedicShadow)
			m_wUnconsciousMedicShadow.SetVisible(show);
		if (m_wUnconsciousMedicIcon)
			m_wUnconsciousMedicIcon.SetVisible(show);
	}

	//! Shows yellow Outline ring + upright Medic icon while keeping the faction colour.
	void SetUnconsciousState(bool unconscious)
	{
		if (m_bVehicleMode || unconscious == m_bUnconscious)
			return;

		m_bUnconscious = unconscious;
		if (unconscious)
			m_bHasUnconsciousSize = false;
		UpdateUnconsciousOverlays();
	}

	protected void ApplyDeadVisual(bool dead)
	{
		if (dead)
		{
			if (m_wDirectionArrowShadow)
				m_wDirectionArrowShadow.SetVisible(false);
			if (m_wDirectionArrowIcon)
				m_wDirectionArrowIcon.SetVisible(false);
			m_wRoot.SetOpacity(0.35);
			return;
		}

		if (m_wDirectionArrowShadow)
			m_wDirectionArrowShadow.SetVisible(!m_bVehicleMode);
		if (m_wDirectionArrowIcon)
			m_wDirectionArrowIcon.SetVisible(!m_bVehicleMode);
		m_wRoot.SetOpacity(1.0);
	}

	void SetDeadState(bool dead)
	{
		if (dead == m_bDead)
			return;

		m_bDead = dead;
		if (!dead)
		{
			m_bHasArrowSize = false;
			m_bHasArrowRot = false;
		}
		ApplyDeadVisual(dead);
		UpdateUnconsciousOverlays();
		ApplyIconTint();
	}

	protected float ComputeZoomT(float pxPerMeter, float maxPx)
	{
		if (pxPerMeter <= ZOOM_CURVE_MIN_PX || maxPx <= ZOOM_CURVE_MIN_PX)
			return 0.0;

		return Math.Clamp(Math.Log(pxPerMeter / ZOOM_CURVE_MIN_PX) / Math.Log(maxPx / ZOOM_CURVE_MIN_PX), 0.0, 1.0);
	}

	protected void ComputeMarkerSize(float pxPerMeter, float worldSizeXD, float worldSizeYD, out float sizeXD, out float sizeYD)
	{
		float t = ComputeZoomT(pxPerMeter, ZOOM_ICON_MAX_PX);
		float minIconSize = Math.Lerp(m_fIconSizeMax, m_fIconSizeMin, t);
		sizeXD = Math.Max(minIconSize, worldSizeXD);
		sizeYD = Math.Max(minIconSize, worldSizeYD);
	}

	//! Off-screen markers are hidden before any slot updates.
	//!
	//! Projection is the exact floating-point form of
	//! SCR_MapEntity.WorldToScreen (same derivation as the PodvalMapLines
	//! canvas projection): world space scaled by the current zoom and
	//! shifted by the current pan, relative to the map widget origin.
	//! WorldToScreen truncates to whole pixels, which steps visibly while
	//! zooming at low px-per-metre values.
	void ProjectPose(float posX, float posZ, float rotation)
	{
		if (!m_MapEntity || !m_wRoot)
			return;

		WorkspaceWidget ws = GetGame().GetWorkspace();
		if (!ws)
			return;

		float zoom = m_MapEntity.GetCurrentZoom();
		if (zoom <= 0.0)
			return;

		vector pan = m_MapEntity.GetCurrentPan();
		vector mapOffset = m_MapEntity.Offset();
		vector mapSize = m_MapEntity.Size();

		float mapWidgetX = 0.0;
		float mapWidgetY = 0.0;
		Widget mapWidget = m_MapEntity.GetMapWidget();
		if (mapWidget)
			mapWidget.GetScreenPos(mapWidgetX, mapWidgetY);

		// Child positions are relative to the parent frame; inside the editor
		// layout that frame is not at the screen origin (fullscreen spectator
		// frame is, so this is a no-op there).
		float parentX = 0.0;
		float parentY = 0.0;
		Widget parent = m_wRoot.GetParent();
		if (parent)
			parent.GetScreenPos(parentX, parentY);

		float relX = (posX - mapOffset[0]) * zoom + pan[0] + (mapWidgetX - parentX);
		float relY = (mapSize[2] + mapOffset[2] - posZ) * zoom + pan[1] + (mapWidgetY - parentY);

		bool culled = false;
		float margin = 128.0;
		float sw = ws.GetWidth();
		float sh = ws.GetHeight();
		float absX = relX + parentX;
		float absY = relY + parentY;
		if (sw > 0 && sh > 0 && (absX < -margin || absX > sw + margin || absY < -margin || absY > sh + margin))
			culled = true;

		if (culled != m_bCulled)
		{
			m_bCulled = culled;
			UpdateRootVisibility();
		}

		if (m_bCulled || IsHidden())
			return;

		float pxPerMeter = ws.DPIUnscale(zoom);
		float worldSize = ws.DPIUnscale(m_fEntitySize * zoom);

		float sizeXD, sizeYD;
		ComputeMarkerSize(pxPerMeter, worldSize, worldSize, sizeXD, sizeYD);

		float rootPosX = ws.DPIUnscale(relX);
		float rootPosY = ws.DPIUnscale(relY);
		if (!m_bHasRootPos || Math.AbsFloat(rootPosX - m_fLastRootX) >= 0.1 || Math.AbsFloat(rootPosY - m_fLastRootY) >= 0.1)
		{
			m_fLastRootX = rootPosX;
			m_fLastRootY = rootPosY;
			m_bHasRootPos = true;
			FrameSlot.SetPos(m_wRoot, rootPosX, rootPosY);
		}

		bool sizeChanged = !m_bHasRootSize || Math.AbsFloat(sizeXD - m_fLastRootSizeX) >= 0.1 || Math.AbsFloat(sizeYD - m_fLastRootSizeY) >= 0.1;
		if (sizeChanged)
		{
			m_fLastRootSizeX = sizeXD;
			m_fLastRootSizeY = sizeYD;
			m_bHasRootSize = true;
			FrameSlot.SetSize(m_wRoot, sizeXD, sizeYD);
		}
		UpdateLabelLayout(sizeXD, sizeYD, pxPerMeter);

		float iconScale = CHAR_BG_SCALE;
		float iconRot = 0.0;
		if (m_bVehicleMode)
		{
			iconScale = 1.0;
			iconRot = rotation + VEHICLE_ROTATION_OFFSET;
		}

		if (sizeChanged)
		{
			float iconW = sizeXD * iconScale;
			float iconH = sizeYD * iconScale;
			float iconX = (sizeXD - iconW) * 0.5;
			float iconY = (sizeYD - iconH) * 0.5;

			if (m_wMarkerShadow)
			{
				FrameSlot.SetPos(m_wMarkerShadow, iconX - OUTLINE_PAD, iconY - OUTLINE_PAD);
				FrameSlot.SetSize(m_wMarkerShadow, iconW + OUTLINE_PAD * 2.0, iconH + OUTLINE_PAD * 2.0);
			}
			if (m_wMarkerIcon)
			{
				FrameSlot.SetPos(m_wMarkerIcon, iconX, iconY);
				FrameSlot.SetSize(m_wMarkerIcon, iconW, iconH);
			}
		}

		if (!m_bHasIconRot || Math.AbsFloat(iconRot - m_fLastIconRot) >= 0.1)
		{
			m_fLastIconRot = iconRot;
			m_bHasIconRot = true;
			if (m_wMarkerShadow)
				m_wMarkerShadow.SetRotation(iconRot);
			if (m_wMarkerIcon)
				m_wMarkerIcon.SetRotation(iconRot);
		}

		if (m_wDirectionArrowIcon && !m_bDead && !m_bVehicleMode)
		{
			if (!m_bHasArrowSize || Math.AbsFloat(sizeXD - m_fLastArrowSizeX) >= 0.1 || Math.AbsFloat(sizeYD - m_fLastArrowSizeY) >= 0.1)
			{
				m_fLastArrowSizeX = sizeXD;
				m_fLastArrowSizeY = sizeYD;
				m_bHasArrowSize = true;

				float arrowW = sizeXD * CHAR_ARROW_SCALE;
				float arrowH = sizeYD * CHAR_ARROW_SCALE;
				float arrowX = (sizeXD - arrowW) * 0.5;
				float arrowY = (sizeYD - arrowH) * 0.5;

				if (m_wDirectionArrowShadow)
				{
					FrameSlot.SetPos(m_wDirectionArrowShadow, arrowX - OUTLINE_PAD, arrowY - OUTLINE_PAD);
					FrameSlot.SetSize(m_wDirectionArrowShadow, arrowW + OUTLINE_PAD * 2.0, arrowH + OUTLINE_PAD * 2.0);
				}
				FrameSlot.SetPos(m_wDirectionArrowIcon, arrowX, arrowY);
				FrameSlot.SetSize(m_wDirectionArrowIcon, arrowW, arrowH);
			}

			if (!m_bHasArrowRot || Math.AbsFloat(rotation - m_fLastArrowRot) >= 0.1)
			{
				m_fLastArrowRot = rotation;
				m_bHasArrowRot = true;
				if (m_wDirectionArrowShadow)
					m_wDirectionArrowShadow.SetRotation(rotation);
				m_wDirectionArrowIcon.SetRotation(rotation);
			}
		}

		if (m_bUnconscious && !m_bDead && !m_bVehicleMode)
		{
			if (!m_bHasUnconsciousSize || Math.AbsFloat(sizeXD - m_fLastUnconsciousSizeX) >= 0.1 || Math.AbsFloat(sizeYD - m_fLastUnconsciousSizeY) >= 0.1)
			{
				m_fLastUnconsciousSizeX = sizeXD;
				m_fLastUnconsciousSizeY = sizeYD;
				m_bHasUnconsciousSize = true;

				float outlineW = sizeXD * CHAR_OUTLINE_SCALE;
				float outlineH = sizeYD * CHAR_OUTLINE_SCALE;
				float outlineX = (sizeXD - outlineW) * 0.5;
				float outlineY = (sizeYD - outlineH) * 0.5;

				if (m_wUnconsciousOutlineShadow)
				{
					FrameSlot.SetPos(m_wUnconsciousOutlineShadow, outlineX - OUTLINE_PAD * 0.5, outlineY - OUTLINE_PAD * 0.5);
					FrameSlot.SetSize(m_wUnconsciousOutlineShadow, outlineW + OUTLINE_PAD, outlineH + OUTLINE_PAD);
				}
				if (m_wUnconsciousOutline)
				{
					FrameSlot.SetPos(m_wUnconsciousOutline, outlineX, outlineY);
					FrameSlot.SetSize(m_wUnconsciousOutline, outlineW, outlineH);
				}

				float medicW = sizeXD * CHAR_MEDIC_SCALE;
				float medicH = sizeYD * CHAR_MEDIC_SCALE;
				float medicX = (sizeXD - medicW) * 0.5;
				float medicY = (sizeYD - medicH) * 0.5;

				if (m_wUnconsciousMedicShadow)
				{
					FrameSlot.SetPos(m_wUnconsciousMedicShadow, medicX - 1.0, medicY - 1.0);
					FrameSlot.SetSize(m_wUnconsciousMedicShadow, medicW + 2.0, medicH + 2.0);
				}
				if (m_wUnconsciousMedicIcon)
				{
					FrameSlot.SetPos(m_wUnconsciousMedicIcon, medicX, medicY);
					FrameSlot.SetSize(m_wUnconsciousMedicIcon, medicW, medicH);
				}
			}
		}
	}
}
