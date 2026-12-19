//! @file PS_SpectatorLabelIconVehicle.c
//! @brief 3D spectator label icon for vehicles, mirroring the character icon:
//! faction-tinted Vehicle_Bcg/Vehicle military-symbol quads, name label on
//! close hover, and the shared vehicle status tooltip on hover.

class PS_SpectatorLabelIconVehicle : PS_SpectatorLabelIcon
{
	protected static const float STATE_CACHE_PERIOD_MS = 350.0;

	protected Vehicle m_eVehicle;
	protected SCR_Faction m_cFaction;
	protected SCR_EditableEntityComponent m_EditableVehicle;
	protected SCR_VehicleFactionAffiliationComponent m_VehicleFactionAffiliation;
	protected SCR_BaseCompartmentManagerComponent m_CompartmentManager;
	protected DamageManagerComponent m_DamageManager;
	protected ImageWidget m_wSpectatorLabelIconBackground;
	protected ImageWidget m_wSpectatorLabelIconCircle;
	protected string m_sLastVehicleName;
	protected SCR_Faction m_LastAppliedFaction;
	protected int m_iLastDestroyedState = -1;
	protected bool m_bHiddenByLock;

	protected float m_fLastStateRefreshTime = -1000.0;
	protected bool m_bStateCacheInitialized;
	protected bool m_bCachedDestroyed;
	protected bool m_bCachedHiddenByLock;
	protected FactionKey m_sLastLockFactionKey;
	protected bool m_bLastLockCheckEnabled;
	protected string m_sCachedVehicleName;
	protected int m_iLastShowNames = -1;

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
		m_CompartmentManager = null;
		m_DamageManager = null;
		if (m_eVehicle)
		{
			m_EditableVehicle = SCR_EditableEntityComponent.GetEditableEntity(m_eVehicle);
			m_VehicleFactionAffiliation = SCR_VehicleFactionAffiliationComponent.Cast(m_eVehicle.FindComponent(SCR_VehicleFactionAffiliationComponent));
			m_CompartmentManager = SCR_BaseCompartmentManagerComponent.Cast(m_eVehicle.FindComponent(SCR_BaseCompartmentManagerComponent));
			m_DamageManager = DamageManagerComponent.Cast(m_eVehicle.FindComponent(DamageManagerComponent));
		}

		SetEntity(vehicle, string.Empty);
		m_sLastVehicleName = string.Empty;
		m_LastAppliedFaction = null;
		m_iLastDestroyedState = -1;
		m_fLastStateRefreshTime = -1000.0;
		m_bStateCacheInitialized = false;
		m_bCachedDestroyed = false;
		m_bCachedHiddenByLock = false;
		m_sLastLockFactionKey = string.Empty;
		m_bLastLockCheckEnabled = false;
		m_sCachedVehicleName = string.Empty;
		m_iLastShowNames = -1;

		RefreshVehicleState_C(string.Empty, false, true);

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
	void RefreshVehicleState_C(FactionKey ownFactionKey, bool checkLock, bool force = false)
	{
		if (!m_eVehicle)
			return;

		BaseWorld world = GetGame().GetWorld();
		float now = 0.0;
		if (world)
			now = world.GetWorldTime();

		bool lockChanged = (checkLock != m_bLastLockCheckEnabled) || (checkLock && ownFactionKey != m_sLastLockFactionKey);
		if (!force && m_bStateCacheInitialized && !lockChanged && (now - m_fLastStateRefreshTime < STATE_CACHE_PERIOD_MS))
			return;

		m_fLastStateRefreshTime = now;
		m_bStateCacheInitialized = true;
		m_bLastLockCheckEnabled = checkLock;
		m_sLastLockFactionKey = ownFactionKey;

		FactionKey lockKey = string.Empty;
		if (checkLock)
			lockKey = ownFactionKey;

		SCR_Faction resolvedFaction;
		bool hiddenByLock;
		ResolveVehicleFactionAndLock_S(m_eVehicle, lockKey, resolvedFaction, hiddenByLock, m_VehicleFactionAffiliation, m_CompartmentManager, m_EditableVehicle);

		if (resolvedFaction)
			m_cFaction = resolvedFaction;
		m_bCachedHiddenByLock = hiddenByLock;
		m_bCachedDestroyed = m_DamageManager && m_DamageManager.GetState() == EDamageState.DESTROYED;

		if (m_EditableVehicle)
		{
			SCR_UIInfo uiInfo = m_EditableVehicle.GetInfo();
			if (uiInfo && !uiInfo.GetName().IsEmpty())
				m_sCachedVehicleName = uiInfo.GetName();
			else
				m_sCachedVehicleName = string.Empty;
		}
		else
		{
			m_sCachedVehicleName = string.Empty;
		}
	}

	//------------------------------------------------------------------------------------------------
	bool EvaluateHiddenByLock_C(FactionKey ownFactionKey, bool checkLock)
	{
		RefreshVehicleState_C(ownFactionKey, checkLock);
		return m_bCachedHiddenByLock;
	}

	//------------------------------------------------------------------------------------------------
	protected void UpdateVehicleVisualState_C()
	{
		if (!m_eVehicle)
			return;

		if (!m_bStateCacheInitialized)
			RefreshVehicleState_C(string.Empty, false, true);

		int destroyedInt = 0;
		if (m_bCachedDestroyed)
			destroyedInt = 1;

		if (destroyedInt == m_iLastDestroyedState && m_cFaction == m_LastAppliedFaction)
			return;

		m_iLastDestroyedState = destroyedInt;
		m_LastAppliedFaction = m_cFaction;

		Color bgColor;
		Color fgColor;
		if (m_cFaction && !m_bCachedDestroyed)
		{
			bgColor = m_cFaction.GetFactionColor();
			fgColor = m_cFaction.GetOutlineFactionColor();
		}
		else if (m_bCachedDestroyed)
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
		if (!m_bStateCacheInitialized)
			RefreshVehicleState_C(string.Empty, false, true);
		return m_cFaction;
	}

	//------------------------------------------------------------------------------------------------
	protected static void CollectVehicleCompartments_S(Vehicle vehicle, out array<BaseCompartmentSlot> outSlots, SCR_BaseCompartmentManagerComponent compartmentManager = null)
	{
		outSlots = {};
		if (!vehicle)
			return;

		if (!compartmentManager)
			compartmentManager = SCR_BaseCompartmentManagerComponent.Cast(vehicle.FindComponent(SCR_BaseCompartmentManagerComponent));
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
	//! Resolves vehicle faction and faction-lock visibility in a single compartment pass.
	static void ResolveVehicleFactionAndLock_S(Vehicle vehicle, FactionKey ownFactionKey, out SCR_Faction outFaction, out bool outHiddenByLock, SCR_VehicleFactionAffiliationComponent vehicleAffiliation = null, SCR_BaseCompartmentManagerComponent compartmentManager = null, SCR_EditableEntityComponent editable = null)
	{
		outFaction = null;
		outHiddenByLock = false;
		if (!vehicle)
			return;

		bool checkLock = !ownFactionKey.IsEmpty();

		if (!vehicleAffiliation)
			vehicleAffiliation = SCR_VehicleFactionAffiliationComponent.Cast(vehicle.FindComponent(SCR_VehicleFactionAffiliationComponent));

		FactionAffiliationComponent affiliation = vehicleAffiliation;
		if (!affiliation)
			affiliation = FactionAffiliationComponent.Cast(vehicle.FindComponent(FactionAffiliationComponent));

		if (affiliation)
			outFaction = SCR_Faction.Cast(affiliation.GetAffiliatedFaction());

		array<BaseCompartmentSlot> compartments;
		CollectVehicleCompartments_S(vehicle, compartments, compartmentManager);

		SCR_Faction aliveOccFaction;
		SCR_Faction deadOccFaction;
		bool hasEnemyOccupant = false;
		bool hasAllyOccupant = false;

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

			if (checkLock)
			{
				if (occFaction.GetFactionKey() != ownFactionKey)
					hasEnemyOccupant = true;
				else
					hasAllyOccupant = true;
			}

			if (!outFaction && !aliveOccFaction)
			{
				DamageManagerComponent dmg = DamageManagerComponent.Cast(character.FindComponent(DamageManagerComponent));
				if (!dmg || dmg.GetState() != EDamageState.DESTROYED)
					aliveOccFaction = occFaction;
				else if (!deadOccFaction)
					deadOccFaction = occFaction;
			}
		}

		if (!outFaction)
		{
			if (aliveOccFaction)
				outFaction = aliveOccFaction;
			else if (deadOccFaction)
				outFaction = deadOccFaction;
		}

		if (!outFaction)
		{
			if (!editable)
				editable = SCR_EditableEntityComponent.GetEditableEntity(vehicle);
			if (editable)
				outFaction = SCR_Faction.Cast(editable.GetFaction());
		}

		if (!outFaction && vehicleAffiliation)
		{
			outFaction = SCR_Faction.Cast(vehicleAffiliation.GetDefaultAffiliatedFaction());
			if (!outFaction)
			{
				FactionKey defaultKey = vehicleAffiliation.GetDefaultFactionKey();
				if (!defaultKey.IsEmpty())
				{
					FactionManager factionManager = GetGame().GetFactionManager();
					if (factionManager)
						outFaction = SCR_Faction.Cast(factionManager.GetFactionByKey(defaultKey));
				}
			}
		}

		if (checkLock)
		{
			if (hasEnemyOccupant)
				outHiddenByLock = true;
			else if (hasAllyOccupant)
				outHiddenByLock = false;
			else
				outHiddenByLock = (!outFaction || outFaction.GetFactionKey() != ownFactionKey);
		}
	}

	//------------------------------------------------------------------------------------------------
	//! Resolves the effective faction of a vehicle: live affiliation, occupants,
	//! editable faction, then default prefab affiliation.
	static SCR_Faction ResolveVehicleFaction_S(Vehicle vehicle)
	{
		SCR_Faction resolved;
		bool ignoredLock;
		ResolveVehicleFactionAndLock_S(vehicle, string.Empty, resolved, ignoredLock);
		return resolved;
	}

	//------------------------------------------------------------------------------------------------
	//! Returns true when a vehicle must be hidden under m_SpectatorFactionLock for ownFactionKey.
	static bool IsVehicleHiddenByLock_S(Vehicle vehicle, FactionKey ownFactionKey)
	{
		if (!vehicle || ownFactionKey.IsEmpty())
			return false;

		SCR_Faction ignoredFaction;
		bool hiddenByLock;
		ResolveVehicleFactionAndLock_S(vehicle, ownFactionKey, ignoredFaction, hiddenByLock);
		return hiddenByLock;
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
		if (m_bHiddenByLock != hidden)
		{
			m_bHiddenByLock = hidden;
			if (hidden && PS_SpectatorMenu.s_SpectatorMenu)
				PS_SpectatorMenu.s_SpectatorMenu.ClearVehicleTooltip_C(this);
		}

		SetRootVisible_C(!hidden);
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

		if (!m_bStateCacheInitialized)
			RefreshVehicleState_C(string.Empty, false, true);

		return m_sCachedVehicleName;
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
			SetRootVisible_C(false);
			return;
		}

		RefreshVehicleState_C(m_sLastLockFactionKey, m_bLastLockCheckEnabled);
		UpdateVehicleVisualState_C();

		if (m_wSpectatorLabel)
		{
			bool showNames = PS_SpectatorSettings.Get().ShowVehicleNames;
			int showNamesInt = 0;
			if (showNames)
				showNamesInt = 1;

			if (showNamesInt != m_iLastShowNames)
			{
				m_iLastShowNames = showNamesInt;
				m_wSpectatorLabel.SetVisible(showNames);
				if (!showNames)
					m_sLastVehicleName = string.Empty;
			}

			if (!showNames)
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
