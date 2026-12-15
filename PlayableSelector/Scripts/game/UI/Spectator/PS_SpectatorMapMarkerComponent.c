//! Spectator map icon for a character. Projects a world pose through
//! SCR_MapEntity and keeps a minimum on-screen size, in the style of the
//! ReforgerReplayV2 map markers but using only vanilla CharacterWrapperUI
//! quads (BG / Arrow / Outline / Medic). There is no dead-body quad in the
//! vanilla set, so the dead state only desaturates the circle, drops the
//! arrow and lowers opacity.
//! @note Hidden state is split into faction lock and alive-list filter so
//! neither writer can resurrect a marker hidden by the other.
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

	protected SCR_MapEntity m_MapEntity;
	protected ImageWidget m_wMarkerShadow;
	protected ImageWidget m_wMarkerIcon;
	protected ImageWidget m_wDirectionArrowShadow;
	protected ImageWidget m_wDirectionArrowIcon;
	protected ImageWidget m_wUnconsciousOutlineShadow;
	protected ImageWidget m_wUnconsciousOutline;
	protected ImageWidget m_wUnconsciousMedicShadow;
	protected ImageWidget m_wUnconsciousMedicIcon;

	protected float m_fEntitySize = 1.5;
	protected bool m_bDead;
	protected bool m_bUnconscious;
	protected ref Color m_SideColor;
	protected bool m_bHiddenByFactionLock;
	protected bool m_bHiddenByFilter;
	protected bool m_bCulled;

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
	}

	void SetEntitySize(float metres)
	{
		m_fEntitySize = metres;
	}

	void SetMarkerColor(Color color)
	{
		if (!color)
			return;

		m_SideColor = color;
		ApplyIconTint();
	}

	protected Color GetDeadColor()
	{
		if (!m_SideColor)
			return Color.Gray;

		Color deadColor = PS_ColorHelper.DesaturateColor(m_SideColor, 0.75);
		deadColor = PS_ColorHelper.ChangeLightColor(deadColor, 0.9);
		return deadColor;
	}

	protected void ApplyIconTint()
	{
		if (!m_SideColor)
			return;

		Color tint = m_SideColor;
		if (m_bDead)
			tint = GetDeadColor();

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

	protected bool IsHidden()
	{
		return m_bHiddenByFactionLock || m_bHiddenByFilter;
	}

	protected void UpdateRootVisibility()
	{
		if (!m_wRoot)
			return;

		m_wRoot.SetVisible(!IsHidden() && !m_bCulled);
	}

	protected void UpdateUnconsciousOverlays()
	{
		bool show = m_bUnconscious && !m_bDead;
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
		if (unconscious == m_bUnconscious)
			return;

		m_bUnconscious = unconscious;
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
			m_wDirectionArrowShadow.SetVisible(true);
		if (m_wDirectionArrowIcon)
			m_wDirectionArrowIcon.SetVisible(true);
		m_wRoot.SetOpacity(1.0);
	}

	void SetDeadState(bool dead)
	{
		if (dead == m_bDead)
			return;

		m_bDead = dead;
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
		float minIconSize = Math.Lerp(CHAR_ICON_SIZE_MAX, CHAR_ICON_SIZE_MIN, t);
		sizeXD = Math.Max(minIconSize, worldSizeXD);
		sizeYD = Math.Max(minIconSize, worldSizeYD);
	}

	//! Off-screen markers are hidden before any slot updates.
	void ProjectPose(float posX, float posZ, float rotation)
	{
		if (!m_MapEntity || !m_wRoot)
			return;

		WorkspaceWidget ws = GetGame().GetWorkspace();
		if (!ws)
			return;

		float screenX, screenY;
		m_MapEntity.WorldToScreen(posX, posZ, screenX, screenY, true);

		bool culled = false;
		float margin = 128.0;
		float sw = ws.GetWidth();
		float sh = ws.GetHeight();
		if (sw > 0 && sh > 0 && (screenX < -margin || screenX > sw + margin || screenY < -margin || screenY > sh + margin))
			culled = true;

		if (culled != m_bCulled)
		{
			m_bCulled = culled;
			UpdateRootVisibility();
		}

		if (m_bCulled || IsHidden())
			return;

		float screenXEnd, screenYEnd;
		m_MapEntity.WorldToScreen(posX + m_fEntitySize, posZ + m_fEntitySize, screenXEnd, screenYEnd, true);

		float screenXD = ws.DPIUnscale(screenX);
		float screenYD = ws.DPIUnscale(screenY);
		float worldSizeXD = ws.DPIUnscale(screenXEnd - screenX);
		float worldSizeYD = ws.DPIUnscale(screenY - screenYEnd); // Y flip

		float pxPerMeter = 0.0;
		if (m_fEntitySize > 0.0)
			pxPerMeter = worldSizeXD / m_fEntitySize;

		float sizeXD, sizeYD;
		ComputeMarkerSize(pxPerMeter, worldSizeXD, worldSizeYD, sizeXD, sizeYD);

		FrameSlot.SetPos(m_wRoot, screenXD, screenYD);
		FrameSlot.SetSize(m_wRoot, sizeXD, sizeYD);

		float iconW = sizeXD * CHAR_BG_SCALE;
		float iconH = sizeYD * CHAR_BG_SCALE;
		float iconX = (sizeXD - iconW) * 0.5;
		float iconY = (sizeYD - iconH) * 0.5;

		if (m_wMarkerShadow)
		{
			FrameSlot.SetPos(m_wMarkerShadow, iconX - OUTLINE_PAD, iconY - OUTLINE_PAD);
			FrameSlot.SetSize(m_wMarkerShadow, iconW + OUTLINE_PAD * 2.0, iconH + OUTLINE_PAD * 2.0);
			m_wMarkerShadow.SetRotation(0.0);
		}
		if (m_wMarkerIcon)
		{
			FrameSlot.SetPos(m_wMarkerIcon, iconX, iconY);
			FrameSlot.SetSize(m_wMarkerIcon, iconW, iconH);
			m_wMarkerIcon.SetRotation(0.0);
		}

		if (m_wDirectionArrowIcon && !m_bDead)
		{
			float arrowW = sizeXD * CHAR_ARROW_SCALE;
			float arrowH = sizeYD * CHAR_ARROW_SCALE;
			float arrowX = (sizeXD - arrowW) * 0.5;
			float arrowY = (sizeYD - arrowH) * 0.5;

			if (m_wDirectionArrowShadow)
			{
				FrameSlot.SetPos(m_wDirectionArrowShadow, arrowX - OUTLINE_PAD, arrowY - OUTLINE_PAD);
				FrameSlot.SetSize(m_wDirectionArrowShadow, arrowW + OUTLINE_PAD * 2.0, arrowH + OUTLINE_PAD * 2.0);
				m_wDirectionArrowShadow.SetRotation(rotation);
			}
			FrameSlot.SetPos(m_wDirectionArrowIcon, arrowX, arrowY);
			FrameSlot.SetSize(m_wDirectionArrowIcon, arrowW, arrowH);
			m_wDirectionArrowIcon.SetRotation(rotation);
		}

		if (m_bUnconscious && !m_bDead)
		{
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
