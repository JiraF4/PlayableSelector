//! @file PS_SpectatorLabelIconVehicle.c
//! @brief 3D spectator label icon for vehicles, mirroring the character icon:
//! faction-tinted Vehicle_Bcg/Vehicle military-symbol quads, name label on
//! close hover, and the shared vehicle status tooltip on hover.

class PS_SpectatorLabelIconVehicle : PS_SpectatorLabelIcon
{
	protected Vehicle m_eVehicle;
	protected SCR_Faction m_cFaction;
	protected ImageWidget m_wSpectatorLabelIconBackground;
	protected ImageWidget m_wSpectatorLabelIconCircle;
	protected string m_sLastVehicleName;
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
		SetEntity(vehicle, string.Empty);
		m_sLastVehicleName = string.Empty;

		if (m_cFaction)
		{
			if (m_wSpectatorLabelIconBackground)
				m_wSpectatorLabelIconBackground.SetColor(m_cFaction.GetFactionColor());
			if (m_wSpectatorLabelIconCircle)
				m_wSpectatorLabelIconCircle.SetColor(m_cFaction.GetOutlineFactionColor());
		}
	}

	//------------------------------------------------------------------------------------------------
	Vehicle GetVehicle_C()
	{
		return m_eVehicle;
	}

	//------------------------------------------------------------------------------------------------
	SCR_Faction GetFaction_C()
	{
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
