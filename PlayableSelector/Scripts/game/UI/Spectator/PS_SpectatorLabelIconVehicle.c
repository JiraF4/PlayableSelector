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
		SCR_Faction resolved = ResolveVehicleFaction_S(m_eVehicle);
		if (resolved)
			return resolved;
		return m_cFaction;
	}

	//------------------------------------------------------------------------------------------------
	protected static void CollectVehicleCompartments_S(Vehicle vehicle, out array<BaseCompartmentSlot> outSlots)
	{
		outSlots = {};
		if (!vehicle)
			return;

		SCR_BaseCompartmentManagerComponent compartmentManager = SCR_BaseCompartmentManagerComponent.Cast(vehicle.FindComponent(SCR_BaseCompartmentManagerComponent));
		if (!compartmentManager)
			return;

		array<BaseCompartmentSlot> typed = {};
		compartmentManager.GetCompartmentsOfType(typed, ECompartmentType.PILOT);
		foreach (BaseCompartmentSlot slot : typed)
			outSlots.Insert(slot);

		typed.Clear();
		compartmentManager.GetCompartmentsOfType(typed, ECompartmentType.TURRET);
		foreach (BaseCompartmentSlot slot : typed)
			outSlots.Insert(slot);

		typed.Clear();
		compartmentManager.GetCompartmentsOfType(typed, ECompartmentType.CARGO);
		foreach (BaseCompartmentSlot slot : typed)
			outSlots.Insert(slot);
	}

	//------------------------------------------------------------------------------------------------
	//! Resolves the effective faction of a vehicle: live affiliation, occupants,
	//! editable faction, then default prefab affiliation.
	static SCR_Faction ResolveVehicleFaction_S(Vehicle vehicle)
	{
		if (!vehicle)
			return null;

		SCR_VehicleFactionAffiliationComponent vehicleAffiliation = SCR_VehicleFactionAffiliationComponent.Cast(vehicle.FindComponent(SCR_VehicleFactionAffiliationComponent));
		FactionAffiliationComponent affiliation = vehicleAffiliation;
		if (!affiliation)
			affiliation = FactionAffiliationComponent.Cast(vehicle.FindComponent(FactionAffiliationComponent));

		if (affiliation)
		{
			SCR_Faction affiliated = SCR_Faction.Cast(affiliation.GetAffiliatedFaction());
			if (affiliated)
				return affiliated;
		}

		array<BaseCompartmentSlot> compartments;
		CollectVehicleCompartments_S(vehicle, compartments);
		SCR_Faction deadOccupantFaction;
		foreach (BaseCompartmentSlot slot : compartments)
		{
			if (!slot)
				continue;

			SCR_ChimeraCharacter character = SCR_ChimeraCharacter.Cast(slot.GetOccupant());
			if (!character)
				continue;

			SCR_Faction occFaction = SCR_Faction.Cast(character.GetFaction());
			if (!occFaction)
				continue;

			DamageManagerComponent dmg = DamageManagerComponent.Cast(character.FindComponent(DamageManagerComponent));
			if (!dmg || dmg.GetState() != EDamageState.DESTROYED)
				return occFaction;

			if (!deadOccupantFaction)
				deadOccupantFaction = occFaction;
		}

		if (deadOccupantFaction)
			return deadOccupantFaction;

		SCR_EditableEntityComponent editable = SCR_EditableEntityComponent.GetEditableEntity(vehicle);
		if (editable)
		{
			SCR_Faction editableFaction = SCR_Faction.Cast(editable.GetFaction());
			if (editableFaction)
				return editableFaction;
		}

		if (vehicleAffiliation)
		{
			SCR_Faction defaultFaction = SCR_Faction.Cast(vehicleAffiliation.GetDefaultAffiliatedFaction());
			if (defaultFaction)
				return defaultFaction;

			FactionKey defaultKey = vehicleAffiliation.GetDefaultFactionKey();
			if (!defaultKey.IsEmpty())
			{
				FactionManager factionManager = GetGame().GetFactionManager();
				if (factionManager)
					return SCR_Faction.Cast(factionManager.GetFactionByKey(defaultKey));
			}
		}

		return null;
	}

	//------------------------------------------------------------------------------------------------
	//! Returns true when a vehicle must be hidden under m_SpectatorFactionLock for ownFactionKey.
	static bool IsVehicleHiddenByLock_S(Vehicle vehicle, FactionKey ownFactionKey)
	{
		if (!vehicle || ownFactionKey.IsEmpty())
			return false;

		array<BaseCompartmentSlot> compartments;
		CollectVehicleCompartments_S(vehicle, compartments);
		bool hasAllyOccupant = false;
		foreach (BaseCompartmentSlot slot : compartments)
		{
			if (!slot)
				continue;

			SCR_ChimeraCharacter character = SCR_ChimeraCharacter.Cast(slot.GetOccupant());
			if (!character)
				continue;

			Faction occFaction = character.GetFaction();
			if (!occFaction)
				continue;

			if (occFaction.GetFactionKey() != ownFactionKey)
				return true;

			hasAllyOccupant = true;
		}

		if (hasAllyOccupant)
			return false;

		SCR_Faction vehicleFaction = ResolveVehicleFaction_S(vehicle);
		if (!vehicleFaction)
			return true;

		return vehicleFaction.GetFactionKey() != ownFactionKey;
	}

	//------------------------------------------------------------------------------------------------
	Widget GetVehicleLabelRoot_C()
	{
		return m_wRoot;
	}

	//------------------------------------------------------------------------------------------------
	bool IsHiddenByLock_C()
	{
		return m_bHiddenByLock;
	}

	//------------------------------------------------------------------------------------------------
	void SetHiddenByLock_C(bool hidden)
	{
		m_bHiddenByLock = hidden;
		if (m_wRoot)
			m_wRoot.SetVisible(!hidden);

		if (hidden && PS_SpectatorMenu.s_SpectatorMenu)
			PS_SpectatorMenu.s_SpectatorMenu.ClearVehicleTooltip_C(this);
	}

	//------------------------------------------------------------------------------------------------
	override bool IsStatusTooltipEligible_C()
	{
		if (m_bHiddenByLock)
			return false;

		return super.IsStatusTooltipEligible_C();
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
