//! @file PS_SpectatorLabelIconVehicle.c
//! @brief 3D spectator label icon for vehicles, mirroring the character icon:
//! faction-tinted Vehicle_Bcg/Vehicle military-symbol quads, name label on
//! close hover, and the shared vehicle status tooltip on hover.

class PS_SpectatorLabelIconVehicle : PS_SpectatorLabelIcon
{
	protected Vehicle m_eVehicle;
	protected SCR_Faction m_cFaction;
	protected SCR_EditableEntityComponent m_EditableVehicle;
	protected SCR_VehicleFactionAffiliationComponent m_VehicleFactionAffiliation;
	protected DamageManagerComponent m_DamageManager;
	protected ImageWidget m_wSpectatorLabelIconBackground;
	protected ImageWidget m_wSpectatorLabelIconCircle;
	protected string m_sLastVehicleName;
	protected SCR_Faction m_LastAppliedFaction;
	protected int m_iLastDestroyedState = -1;
	protected bool m_bHiddenByLock;

	//------------------------------------------------------------------------------------------------
	override void HandlerAttached(Widget w)
	{
		m_wSpectatorLabelIconBackground = ImageWidget.Cast(w.FindAnyWidget("SpectatorLabelIconBackground"));
		m_wSpectatorLabelIconCircle = ImageWidget.Cast(w.FindAnyWidget("SpectatorLabelIconCircle"));
		super.HandlerAttached(w);
	}

	//------------------------------------------------------------------------------------------------
	void SetVehicle_C(Vehicle vehicle, SCR_Faction faction)
	{
		m_eVehicle = vehicle;
		m_cFaction = faction;
		m_EditableVehicle = null;
		m_VehicleFactionAffiliation = null;
		m_DamageManager = null;
		if (m_eVehicle)
		{
			m_EditableVehicle = SCR_EditableEntityComponent.GetEditableEntity(m_eVehicle);
			m_VehicleFactionAffiliation = SCR_VehicleFactionAffiliationComponent.Cast(m_eVehicle.FindComponent(SCR_VehicleFactionAffiliationComponent));
			m_DamageManager = DamageManagerComponent.Cast(m_eVehicle.FindComponent(DamageManagerComponent));
		}

		SetEntity(vehicle, string.Empty);
		m_sLastVehicleName = string.Empty;
		m_LastAppliedFaction = null;
		m_iLastDestroyedState = -1;

		if (m_wSpectatorLabelIcon)
		{
			SCR_UIInfo uiInfo = GetVehicleUIInfo_C();
			bool hasIcon = false;
			if (uiInfo)
				hasIcon = uiInfo.SetIconTo(m_wSpectatorLabelIcon);
			m_wSpectatorLabelIcon.SetVisible(hasIcon);
		}

		UpdateVehicleVisualState_C();
	}

	//------------------------------------------------------------------------------------------------
	protected override vector GetWorldTrackPosition_C()
	{
		if (m_EditableVehicle)
		{
			vector pos;
			if (m_EditableVehicle.GetPos(pos))
				return pos;
		}

		if (m_eVehicle)
		{
			vector mins, maxs;
			m_eVehicle.GetBounds(mins, maxs);
			return m_eVehicle.CoordToParent((mins + maxs) * 0.5);
		}

		return super.GetWorldTrackPosition_C();
	}

	//------------------------------------------------------------------------------------------------
	protected void UpdateVehicleVisualState_C()
	{
		if (!m_eVehicle)
			return;

		bool isDestroyed = m_DamageManager && m_DamageManager.GetState() == EDamageState.DESTROYED;
		SCR_Faction currentFaction = GetFaction_C();

		int destroyedInt = 0;
		if (isDestroyed)
			destroyedInt = 1;

		if (destroyedInt == m_iLastDestroyedState && currentFaction == m_LastAppliedFaction)
			return;

		m_iLastDestroyedState = destroyedInt;
		m_LastAppliedFaction = currentFaction;
		m_cFaction = currentFaction;

		Color bgColor;
		Color fgColor;
		if (currentFaction && !isDestroyed)
		{
			bgColor = currentFaction.GetFactionColor();
			fgColor = currentFaction.GetOutlineFactionColor();
		}
		else if (isDestroyed)
		{
			bgColor = UIColors.EDITOR_ICON_COLOR_DESTROYED;
			fgColor = Color.FromInt(Color.BLACK);
		}
		else
		{
			bgColor = UIColors.EDITOR_ICON_COLOR_NEUTRAL;
			fgColor = Color.FromInt(Color.BLACK);
		}

		if (m_wSpectatorLabelIconBackground)
			m_wSpectatorLabelIconBackground.SetColor(bgColor);
		if (m_wSpectatorLabelIconCircle)
			m_wSpectatorLabelIconCircle.SetColor(fgColor);
		if (m_wSpectatorLabelIcon)
			m_wSpectatorLabelIcon.SetColor(fgColor);
	}

	//------------------------------------------------------------------------------------------------
	SCR_UIInfo GetVehicleUIInfo_C()
	{
		if (!m_eVehicle)
			return null;

		if (!m_EditableVehicle)
			m_EditableVehicle = SCR_EditableEntityComponent.GetEditableEntity(m_eVehicle);
		if (!m_EditableVehicle)
			return null;

		return m_EditableVehicle.GetInfo();
	}

	//------------------------------------------------------------------------------------------------
	Vehicle GetVehicle_C()
	{
		return m_eVehicle;
	}

	//------------------------------------------------------------------------------------------------
	SCR_Faction GetFaction_C()
	{
		if (m_EditableVehicle)
			return SCR_Faction.Cast(m_EditableVehicle.GetFaction());
		if (m_VehicleFactionAffiliation)
			return SCR_Faction.Cast(m_VehicleFactionAffiliation.GetAffiliatedFaction());
		return m_cFaction;
	}

	//------------------------------------------------------------------------------------------------
	Widget GetVehicleLabelRoot_C()
	{
		return m_wRoot;
	}

	//------------------------------------------------------------------------------------------------
	void SetHiddenByLock_C(bool hidden)
	{
		m_bHiddenByLock = hidden;
		if (m_wRoot)
			m_wRoot.SetVisible(!hidden);
	}

	//------------------------------------------------------------------------------------------------
	void RemoveVehicleLabel_C()
	{
		if (PS_SpectatorMenu.s_SpectatorMenu)
			PS_SpectatorMenu.s_SpectatorMenu.ClearVehicleTooltip_C(this);

		if (m_wRoot)
			m_wRoot.RemoveFromHierarchy();
	}

	//------------------------------------------------------------------------------------------------
	string GetVehicleName_C()
	{
		if (!m_eVehicle)
			return string.Empty;

		SCR_EditableEntityComponent editable = SCR_EditableEntityComponent.GetEditableEntity(m_eVehicle);
		if (editable)
		{
			SCR_UIInfo uiInfo = editable.GetInfo();
			if (uiInfo && !uiInfo.GetName().IsEmpty())
				return uiInfo.GetName();
		}

		return string.Empty;
	}

	//------------------------------------------------------------------------------------------------
	override bool OnMouseEnter(Widget w, int x, int y)
	{
		bool res = super.OnMouseEnter(w, x, y);
		if (!m_bHiddenByLock && IsStatusTooltipEligible_C() && PS_SpectatorMenu.s_SpectatorMenu)
			PS_SpectatorMenu.s_SpectatorMenu.ShowVehicleTooltip_C(this);
		return res;
	}

	//------------------------------------------------------------------------------------------------
	override bool OnMouseLeave(Widget w, Widget enterW, int x, int y)
	{
		bool res = super.OnMouseLeave(w, enterW, x, y);
		if (PS_SpectatorMenu.s_SpectatorMenu)
			PS_SpectatorMenu.s_SpectatorMenu.ClearVehicleTooltip_C(this);
		return res;
	}

	//------------------------------------------------------------------------------------------------
	override void UpdateLabel()
	{
		if (m_bHiddenByLock)
		{
			if (m_wRoot)
				m_wRoot.SetOpacity(0.0);
			return;
		}

		UpdateVehicleVisualState_C();

		if (m_wSpectatorLabel)
		{
			bool showNames = PS_SpectatorSettings.Get().ShowVehicleNames;
			m_wSpectatorLabel.SetVisible(showNames);
			if (!showNames)
			{
				m_sLastVehicleName = string.Empty;
				return;
			}
		}

		if (!m_wSpectatorLabelText)
			return;

		// RichTextWidget inside a SizeToContent container skips layout rebuild
		// while hidden; reset the cache so text re-applies when shown again.
		if (!m_wSpectatorLabelText.IsVisibleInHierarchy())
		{
			m_sLastVehicleName = string.Empty;
			return;
		}

		string newText = GetVehicleName_C();
		if (newText != m_sLastVehicleName)
		{
			m_wSpectatorLabelText.SetText(newText);
			m_sLastVehicleName = newText;
		}
	}
}
