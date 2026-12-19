//------------------------------------------------------------------------------------------------
[ComponentEditorProps(category: "GameScripted/GameMode/Components", description: "", color: "0 0 255 255", icon: HYBRID_COMPONENT_ICON)]
class PS_SpectatorLabelsManagerClass: ScriptComponentClass
{
	
};


class PS_VehicleMapMarkerCache
{
	DamageManagerComponent m_DamageManager;
	SCR_VehicleFactionAffiliationComponent m_VehicleAffiliation;
	SCR_BaseCompartmentManagerComponent m_CompartmentManager;
	SCR_EditableEntityComponent m_Editable;
	SCR_Faction m_Faction;
	bool m_bHiddenByLock;
	bool m_bDestroyed;
	bool m_bInitialized;
}

class PS_SpectatorLabelsManager : ScriptComponent
{
	ref array<PS_SpectatorLabel> m_aSpectatorLabels = new array<PS_SpectatorLabel>();

	protected static const ResourceName VEHICLE_MARKER_LAYOUT = "{7B5E4C2A91D3F608}UI/Spectator/PS_SpectatorMapMarker.layout";
	protected static const ResourceName VEHICLE_ATLAS = "{F3A9B47F55BE8D2B}UI/Textures/Icons/PS_Atlas_x64.imageset";
	protected static const float VEHICLE_SYNC_PERIOD_MS = 500.0;
	// Same px-per-metre threshold the spectator name path uses.
	protected static const float MAP_NAME_ZOOM_THRESHOLD = 0.25;

	// Vehicle map markers keyed by RplId. The widget pool is reconciled against
	// locally streamed Vehicle instances, while poses update every frame.
	protected ref map<RplId, PS_SpectatorMapMarkerComponent> m_mVehicleMarkers = new map<RplId, PS_SpectatorMapMarkerComponent>();
	protected ref map<RplId, ref PS_VehicleMapMarkerCache> m_mVehicleMarkerCaches = new map<RplId, ref PS_VehicleMapMarkerCache>();
	protected ref map<RplId, Vehicle> m_mVehiclesCache = new map<RplId, Vehicle>();
	protected float m_fVehicleSyncTime = -1000.0;
	protected Widget m_wLastVehicleMapFrame;
	protected bool m_bVehicleMarkersHidden;
	protected bool m_bLastVehicleForceShowAll;
	protected FactionKey m_sLastVehicleLockFaction;
	protected bool m_bLastVehicleLockEnabled;

	protected float m_fLastCharMapPassTime = -1.0;
	protected float m_fLastCharMapPassZoom = -1.0;
	protected vector m_vLastCharMapPassPan;
	protected bool m_bLastCharMapPassEditor;

	protected float m_fLastVehMapPassTime = -1.0;
	protected float m_fLastVehMapPassZoom = -1.0;
	protected vector m_vLastVehMapPassPan;
	protected bool m_bLastVehMapPassEditor;

	// Map instance subscribed to pan/zoom invokers; markers are re-projected
	// synchronously in those callbacks (see RefreshMarkersForMapView).
	protected SCR_MapEntity m_MapsViewEntity;
	protected bool m_bMapViewRefreshing;

	// more singletons for singletons god, make our spagetie kingdom great
	static PS_SpectatorLabelsManager GetInstance() 
	{
		BaseGameMode gameMode = GetGame().GetGameMode();
		if (gameMode)
			return PS_SpectatorLabelsManager.Cast(gameMode.FindComponent(PS_SpectatorLabelsManager));
		else
			return null;
	}
	
	override void OnPostInit(IEntity owner)
	{
		super.OnPostInit(owner);
		// Without the FRAME event mask EOnFrame is never called on a plain
		// ScriptComponent (unlike SCR_BaseGameModeComponent subclasses).
		SetEventMask(owner, EntityEvent.FRAME);
	}

	protected SCR_EditorManagerEntity GetLocalEditor()
	{
		SCR_EditorManagerCore editorCore = SCR_EditorManagerCore.Cast(SCR_EditorManagerCore.GetInstance(SCR_EditorManagerCore));
		if (!editorCore)
			return null;

		return editorCore.GetEditorManager();
	}

	void RegistrateLabel(PS_SpectatorLabel label)
	{
		m_aSpectatorLabels.Insert(label);
	}
	
	void UnRegistrateLabel(PS_SpectatorLabel label)
	{
		m_aSpectatorLabels.RemoveItem(label);
	}

	//! @note The Game Master has no spectator menu driving UpdateMarker, so
	//! while the local player owns the open editor the manager drives the
	//! character markers, their map names and the vehicle markers itself,
	//! bypassing the spectator faction lock and alive-list filter.
	override void EOnFrame(IEntity owner, float timeSlice)
	{
		super.EOnFrame(owner, timeSlice);

		int localPlayerId = SCR_PlayerController.GetLocalPlayerId();
		if (localPlayerId <= 0)
			return;

		SCR_MapEntity mapEntity = SCR_MapEntity.GetMapInstance();
		if (!mapEntity)
			return;

		EnsureMapViewSubscription(mapEntity);

		if (!IsLocalEditorOpen(localPlayerId))
			return;

		// No IsOpen() gate here: the editor map is not the fullscreen map
		// menu, so it must not be treated like the spectator fullscreen map.
		Widget frame = ResolveMapFrame(mapEntity);
		if (!frame)
			return;

		UpdateCharacterMarkersGM(mapEntity, frame);
		UpdateVehicleMarkers(mapEntity, true, true);
	}

	protected bool IsSpectatorMenuOnTop()
	{
		PS_SpectatorMenu menu = PS_SpectatorMenu.s_SpectatorMenu;
		if (!menu)
			return false;

		MenuManager menuManager = GetGame().GetMenuManager();
		return menuManager && menuManager.GetTopMenu() == menu;
	}

	protected bool IsLocalEditorOpen(int localPlayerId)
	{
		SCR_EditorManagerEntity localEditor = GetLocalEditor();
		if (localEditor && localEditor.IsOpened())
			return true;

		return PS_FirstPersonAccess.IsGameMaster(localPlayerId);
	}

	protected bool ShouldSkipCharacterMapPass(SCR_MapEntity mapEntity, bool editorMode)
	{
		if (!mapEntity)
			return true;

		BaseWorld world = GetGame().GetWorld();
		if (!world)
			return false;

		float now = world.GetWorldTime();
		float zoom = mapEntity.GetCurrentZoom();
		vector pan = mapEntity.GetCurrentPan();

		if (m_fLastCharMapPassTime == now && m_fLastCharMapPassZoom == zoom && m_vLastCharMapPassPan == pan && m_bLastCharMapPassEditor == editorMode)
			return true;

		m_fLastCharMapPassTime = now;
		m_fLastCharMapPassZoom = zoom;
		m_vLastCharMapPassPan = pan;
		m_bLastCharMapPassEditor = editorMode;
		return false;
	}

	protected bool ShouldSkipVehicleMapPass(SCR_MapEntity mapEntity, bool editorMode)
	{
		if (!mapEntity)
			return true;

		BaseWorld world = GetGame().GetWorld();
		if (!world)
			return false;

		float now = world.GetWorldTime();
		float zoom = mapEntity.GetCurrentZoom();
		vector pan = mapEntity.GetCurrentPan();

		if (m_fLastVehMapPassTime == now && m_fLastVehMapPassZoom == zoom && m_vLastVehMapPassPan == pan && m_bLastVehMapPassEditor == editorMode)
			return true;

		m_fLastVehMapPassTime = now;
		m_fLastVehMapPassZoom = zoom;
		m_vLastVehMapPassPan = pan;
		m_bLastVehMapPassEditor = editorMode;
		return false;
	}

	protected void UpdateCharacterMarkersGM(SCR_MapEntity mapEntity, Widget frame)
	{
		if (ShouldSkipCharacterMapPass(mapEntity, true))
			return;

		bool showNames = mapEntity.GetCurrentZoom() >= MAP_NAME_ZOOM_THRESHOLD && PS_SpectatorSettings.Get().ShowMapPlayerNames;
		foreach (PS_SpectatorLabel label : m_aSpectatorLabels)
		{
			if (!label)
				continue;

			label.SetForceShowAllFactions(true);
			label.UpdateMarker();
			label.SetForceShowAllFactions(false);

			// Names are resolved from the label itself, not through the
			// spectator label icon: that icon exists only after the spectator
			// menu created it, so in a pure GM session it may be missing and
			// names would never be set at any zoom.
			PS_SpectatorMapMarkerComponent marker = label.GetMapMarkerComponent();
			PS_SpectatorLabelCharacter charLabel = PS_SpectatorLabelCharacter.Cast(label);
			if (marker && charLabel)
			{
				string playerName = string.Empty;
				if (showNames)
					playerName = charLabel.GetMapPlayerName();
				marker.SetLabel(playerName);
			}
		}
	}

	void UpdateCharacterMarkersSpectator(SCR_MapEntity mapEntity)
	{
		if (!mapEntity || !mapEntity.IsOpen())
			return;

		if (ShouldSkipCharacterMapPass(mapEntity, false))
			return;

		foreach (PS_SpectatorLabel label : m_aSpectatorLabels)
		{
			if (!label)
				continue;

			label.UpdateMarker();
			PS_SpectatorLabelIconCharacter charIcon = PS_SpectatorLabelIconCharacter.Cast(label.GetLabelIcon());
			if (charIcon)
				charIcon.UpdateMapName(mapEntity, null);
		}
	}

	// --------------------------------------------------------------------------------------------
	// Map view (pan/zoom) synchronisation

	protected void EnsureMapViewSubscription(SCR_MapEntity mapEntity)
	{
		if (!mapEntity || m_MapsViewEntity == mapEntity)
			return;

		if (m_MapsViewEntity)
		{
			m_MapsViewEntity.GetOnMapPan().Remove(OnMapViewChangedPan);
			m_MapsViewEntity.GetOnMapZoom().Remove(OnMapViewChangedZoom);
		}

		m_MapsViewEntity = mapEntity;
		m_MapsViewEntity.GetOnMapPan().Insert(OnMapViewChangedPan);
		m_MapsViewEntity.GetOnMapZoom().Insert(OnMapViewChangedZoom);
	}

	protected void OnMapViewChangedPan(float x, float y, bool adjustedPan)
	{
		RefreshMarkersForMapView();
	}

	protected void OnMapViewChangedZoom(float zoom)
	{
		RefreshMarkersForMapView();
	}

	//! Re-projects every marker synchronously while the map entity applies
	//! a pan/zoom step, so markers stay glued to the terrain instead of
	//! lagging one frame behind it: the per-frame EOnFrame and spectator
	//! menu updates run on a different schedule than the map view
	//! interpolation, which made markers swim during zoom/pan.
	protected void RefreshMarkersForMapView()
	{
		if (m_bMapViewRefreshing)
			return;

		SCR_MapEntity mapEntity = SCR_MapEntity.GetMapInstance();
		if (!mapEntity)
			return;

		m_bMapViewRefreshing = true;

		int localPlayerId = SCR_PlayerController.GetLocalPlayerId();
		if (localPlayerId > 0 && IsLocalEditorOpen(localPlayerId))
		{
			Widget frame = ResolveMapFrame(mapEntity);
			if (frame)
			{
				UpdateCharacterMarkersGM(mapEntity, frame);
				UpdateVehicleMarkers(mapEntity, true, true);
			}
		}
		// The map instance is shared by every map menu (spectator, briefing,
		// preview), and IsOpen() is true for all of them; markers belong only
		// to the spectator map, so gate on the spectator menu being on top.
		// Preview/briefing must never create markers here.
		else if (mapEntity.IsOpen() && IsSpectatorMenuOnTop())
		{
			UpdateCharacterMarkersSpectator(mapEntity);
			UpdateVehicleMarkers(mapEntity, false);
		}

		m_bMapViewRefreshing = false;
	}

	override void OnDelete(IEntity owner)
	{
		if (m_MapsViewEntity)
		{
			m_MapsViewEntity.GetOnMapPan().Remove(OnMapViewChangedPan);
			m_MapsViewEntity.GetOnMapZoom().Remove(OnMapViewChangedZoom);
			m_MapsViewEntity = null;
		}
		super.OnDelete(owner);
	}

	void ~PS_SpectatorLabelsManager()
	{
		if (m_MapsViewEntity)
		{
			m_MapsViewEntity.GetOnMapPan().Remove(OnMapViewChangedPan);
			m_MapsViewEntity.GetOnMapZoom().Remove(OnMapViewChangedZoom);
			m_MapsViewEntity = null;
		}
	}

	protected Widget ResolveMapFrame(SCR_MapEntity mapEntity)
	{
		Widget mapRoot = mapEntity.GetMapMenuRoot();
		if (!mapRoot)
			return null;

		Widget frame = mapRoot.FindAnyWidget(SCR_MapConstants.MAP_FRAME_NAME);
		if (frame)
			return frame;

		return mapRoot;
	}

	// --------------------------------------------------------------------------------------------
	// Playable vehicle markers

	void UpdateVehicleMarkers(SCR_MapEntity mapEntity, bool forceShowAll, bool editorMode = false)
	{
		if (!mapEntity)
			return;

		if (!editorMode && !mapEntity.IsOpen())
		{
			HideAllVehicleMarkers();
			return;
		}

		if (ShouldSkipVehicleMapPass(mapEntity, editorMode))
			return;

		m_bVehicleMarkersHidden = false;

		Widget frame = ResolveMapFrame(mapEntity);
		if (!frame)
			return;

		float now = GetGame().GetWorld().GetWorldTime();
		bool syncNeeded = (frame != m_wLastVehicleMapFrame) || (now - m_fVehicleSyncTime >= VEHICLE_SYNC_PERIOD_MS);
		if (syncNeeded)
		{
			m_wLastVehicleMapFrame = frame;
			m_fVehicleSyncTime = now;
			CollectVehiclesInto(m_mVehiclesCache);
			SyncVehiclePool(m_mVehiclesCache, frame);
		}

		UpdateVehiclePoses(forceShowAll, syncNeeded);
	}

	protected void HideAllVehicleMarkers()
	{
		if (m_bVehicleMarkersHidden)
			return;
		m_bVehicleMarkersHidden = true;

		foreach (RplId vehicleId, PS_SpectatorMapMarkerComponent marker : m_mVehicleMarkers)
		{
			if (!marker)
				continue;

			marker.SetHiddenByFactionLock(true);
			marker.SetHiddenByFilter(true);
		}
	}

	protected void CollectVehiclesInto(notnull map<RplId, Vehicle> vehicles)
	{
		vehicles.Clear();
		foreach (Vehicle vehicle : Vehicle.m_aVehicles_PS)
		{
			if (!vehicle)
				continue;

			RplId vehicleId = Replication.FindItemId(vehicle);
			if (vehicleId == RplId.Invalid())
				continue;

			vehicles.Insert(vehicleId, vehicle);
		}
	}

	protected void SyncVehiclePool(map<RplId, Vehicle> vehicles, Widget frame)
	{
		array<RplId> staleIds = {};
		foreach (RplId vehicleId, PS_SpectatorMapMarkerComponent marker : m_mVehicleMarkers)
		{
			if (!vehicles.Contains(vehicleId))
			{
				staleIds.Insert(vehicleId);
				continue;
			}

			if (marker && marker.GetMarkerRoot() && marker.GetMarkerRoot().GetParent() != frame)
				staleIds.Insert(vehicleId);
		}

		foreach (RplId staleId : staleIds)
		{
			PS_SpectatorMapMarkerComponent staleMarker = m_mVehicleMarkers.Get(staleId);
			if (staleMarker && staleMarker.GetMarkerRoot())
				staleMarker.GetMarkerRoot().RemoveFromHierarchy();
			m_mVehicleMarkers.Remove(staleId);
			m_mVehicleMarkerCaches.Remove(staleId);
		}

		foreach (RplId vehicleId, Vehicle vehicle : vehicles)
		{
			if (m_mVehicleMarkers.Contains(vehicleId))
				continue;

			Widget root = GetGame().GetWorkspace().CreateWidgets(VEHICLE_MARKER_LAYOUT, frame);
			if (!root)
				continue;

			PS_SpectatorMapMarkerComponent marker = PS_SpectatorMapMarkerComponent.Cast(root.FindHandler(PS_SpectatorMapMarkerComponent));
			if (!marker)
			{
				root.RemoveFromHierarchy();
				continue;
			}

			string quad = GetVehicleQuad(vehicle);
			marker.SetEntity(vehicle);
			marker.SetVehicleMode(true);
			marker.SetMarkerQuad(VEHICLE_ATLAS, quad);
			marker.SetEntitySize(GetVehicleWorldSize(quad));
			marker.SetIconSizeRange(21.0, 34.0);

			PS_VehicleMapMarkerCache cache = new PS_VehicleMapMarkerCache();
			cache.m_DamageManager = DamageManagerComponent.Cast(vehicle.FindComponent(DamageManagerComponent));
			cache.m_VehicleAffiliation = SCR_VehicleFactionAffiliationComponent.Cast(vehicle.FindComponent(SCR_VehicleFactionAffiliationComponent));
			cache.m_CompartmentManager = SCR_BaseCompartmentManagerComponent.Cast(vehicle.FindComponent(SCR_BaseCompartmentManagerComponent));
			cache.m_Editable = SCR_EditableEntityComponent.GetEditableEntity(vehicle);

			SCR_Faction faction;
			bool ignoredLock;
			PS_SpectatorLabelIconVehicle.ResolveVehicleFactionAndLock_S(vehicle, string.Empty, faction, ignoredLock, cache.m_VehicleAffiliation, cache.m_CompartmentManager, cache.m_Editable);
			cache.m_Faction = faction;
			if (faction)
				marker.SetMarkerColor(faction.GetOutlineFactionColor());

			m_mVehicleMarkers.Insert(vehicleId, marker);
			m_mVehicleMarkerCaches.Insert(vehicleId, cache);
		}
	}

	protected void UpdateVehiclePoses(bool forceShowAll, bool refreshState)
	{
		PS_GameModeCoop gameModeCoop = PS_GameModeCoop.Cast(GetGame().GetGameMode());
		PS_PlayableManager playableManager = PS_PlayableManager.GetInstance();

		bool factionLock = !forceShowAll && gameModeCoop && gameModeCoop.GetSpectatorFactionLock() && !PS_FirstPersonAccess.IsPrivilegedLocal();
		FactionKey ownFactionKey;
		if (factionLock)
		{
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

		if (forceShowAll != m_bLastVehicleForceShowAll || factionLock != m_bLastVehicleLockEnabled || (factionLock && ownFactionKey != m_sLastVehicleLockFaction))
		{
			m_bLastVehicleForceShowAll = forceShowAll;
			m_bLastVehicleLockEnabled = factionLock;
			m_sLastVehicleLockFaction = ownFactionKey;
			refreshState = true;
		}

		FactionKey lockKey = string.Empty;
		if (factionLock)
			lockKey = ownFactionKey;

		PS_AlivePlayerList aliveList = null;
		if (!forceShowAll && PS_SpectatorMenu.s_SpectatorMenu)
			aliveList = PS_SpectatorMenu.s_SpectatorMenu.GetAlivePlayerList();

		bool hiddenBySettings = !PS_SpectatorSettings.Get().ShowMapIcons;

		foreach (RplId vehicleId, PS_SpectatorMapMarkerComponent marker : m_mVehicleMarkers)
		{
			if (!marker)
				continue;

			Vehicle vehicle = Vehicle.Cast(marker.GetMarkerEntity());
			if (!vehicle)
			{
				marker.SetHiddenByFactionLock(true);
				continue;
			}

			PS_VehicleMapMarkerCache cache = m_mVehicleMarkerCaches.Get(vehicleId);
			if (!cache)
			{
				cache = new PS_VehicleMapMarkerCache();
				cache.m_DamageManager = DamageManagerComponent.Cast(vehicle.FindComponent(DamageManagerComponent));
				cache.m_VehicleAffiliation = SCR_VehicleFactionAffiliationComponent.Cast(vehicle.FindComponent(SCR_VehicleFactionAffiliationComponent));
				cache.m_CompartmentManager = SCR_BaseCompartmentManagerComponent.Cast(vehicle.FindComponent(SCR_BaseCompartmentManagerComponent));
				cache.m_Editable = SCR_EditableEntityComponent.GetEditableEntity(vehicle);
				m_mVehicleMarkerCaches.Insert(vehicleId, cache);
			}

			if (refreshState || !cache.m_bInitialized)
			{
				bool hiddenByLock = false;
				SCR_Faction resolvedFaction;
				PS_SpectatorLabelIconVehicle.ResolveVehicleFactionAndLock_S(vehicle, lockKey, resolvedFaction, hiddenByLock, cache.m_VehicleAffiliation, cache.m_CompartmentManager, cache.m_Editable);
				cache.m_Faction = resolvedFaction;
				if (forceShowAll || !factionLock)
					cache.m_bHiddenByLock = false;
				else
					cache.m_bHiddenByLock = hiddenByLock;

				cache.m_bDestroyed = cache.m_DamageManager && cache.m_DamageManager.GetState() == EDamageState.DESTROYED;
				cache.m_bInitialized = true;

				if (cache.m_Faction)
					marker.SetMarkerColor(cache.m_Faction.GetOutlineFactionColor());
				marker.SetDeadState(cache.m_bDestroyed);
				marker.SetHiddenByFactionLock(cache.m_bHiddenByLock);
			}

			bool hiddenByFilter = false;
			if (!forceShowAll && aliveList && cache.m_Faction && !aliveList.IsFactionSelected(cache.m_Faction))
				hiddenByFilter = true;

			marker.SetHiddenByFilter(hiddenByFilter);
			marker.SetHiddenBySettings(hiddenBySettings);

			if (cache.m_bHiddenByLock || hiddenByFilter || hiddenBySettings)
				continue;

			vector origin = vehicle.GetOrigin();
			marker.ProjectPose(origin[0], origin[2], vehicle.GetYawPitchRoll()[0]);
		}
	}

	protected string GetVehicleQuad(Vehicle vehicle)
	{
		IEntity usageOwner;
		SCR_AIVehicleUsageComponent usage = SCR_AIVehicleUsageComponent.FindOnNearestParent(vehicle, usageOwner);

		EAIVehicleType aiType = EAIVehicleType.INVALID;
		if (usage)
			aiType = usage.GetVehicleType();

		if (aiType == EAIVehicleType.AIRCRAFT_HELICOPTER || aiType == EAIVehicleType.AIRCRAFT_PLANE)
			return "Helicopter2";
		if (aiType == EAIVehicleType.GROUND_VEHICLE_TRACKED)
			return "Tank2";

		if (vehicle.FindComponent(VehicleHelicopterSimulation))
			return "Helicopter2";

		EVehicleType vehicleType = vehicle.m_eVehicleType;
		if (vehicleType == EVehicleType.APC)
			return "APC2";
		if (vehicleType == EVehicleType.TRUCK || vehicleType == EVehicleType.SUPPLY_TRUCK || vehicleType == EVehicleType.FUEL_TRUCK || vehicleType == EVehicleType.COMM_TRUCK || vehicleType == EVehicleType.REPAIR || vehicleType == EVehicleType.ARSENAL)
			return "Truck2";

		return "Car2";
	}

	protected float GetVehicleWorldSize(string quad)
	{
		if (quad == "Helicopter2")
			return 24.0;
		if (quad == "Car2")
			return 8.0;

		return 14.0;
	}
}
