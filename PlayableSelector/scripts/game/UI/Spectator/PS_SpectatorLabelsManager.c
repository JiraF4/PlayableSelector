//------------------------------------------------------------------------------------------------
[ComponentEditorProps(category: "GameScripted/GameMode/Components", description: "", color: "0 0 255 255", icon: HYBRID_COMPONENT_ICON)]
class PS_SpectatorLabelsManagerClass: ScriptComponentClass
{
	
};


class PS_SpectatorLabelsManager : ScriptComponent
{
	ref array<PS_SpectatorLabel> m_aSpectatorLabels = new array<PS_SpectatorLabel>();

	protected static const ResourceName VEHICLE_MARKER_LAYOUT = "{7B5E4C2A91D3F608}UI/Spectator/PS_SpectatorMapMarker.layout";
	protected static const ResourceName VEHICLE_ATLAS = "{F3A9B47F55BE8D2B}UI/Textures/Icons/PS_Atlas_x64.imageset";
	protected static const float VEHICLE_SYNC_PERIOD_MS = 500.0;
	// Same px-per-metre threshold the spectator name path uses.
	protected static const float MAP_NAME_ZOOM_THRESHOLD = 0.25;

	// Playable-vehicle map markers by vehicle RplId. The widgets live in the
	// same static map frame as the character markers; the pool is re-synced
	// with PS_PlayableManager on a timer, poses update every frame.
	protected ref map<RplId, PS_SpectatorMapMarkerComponent> m_mVehicleMarkers = new map<RplId, PS_SpectatorMapMarkerComponent>();
	protected float m_fVehicleSyncTime;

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

	protected void UpdateCharacterMarkersGM(SCR_MapEntity mapEntity, Widget frame)
	{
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
				if (mapEntity.GetCurrentZoom() >= MAP_NAME_ZOOM_THRESHOLD && PS_SpectatorSettings.Get().ShowMapPlayerNames)
					playerName = charLabel.GetMapPlayerName();
				marker.SetLabel(playerName);
			}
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
			foreach (PS_SpectatorLabel label : m_aSpectatorLabels)
			{
				if (label)
					label.UpdateMarker();
			}

			UpdateVehicleMarkers(mapEntity, false);
		}

		m_bMapViewRefreshing = false;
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

		Widget frame = ResolveMapFrame(mapEntity);
		if (!frame)
			return;

		PS_PlayableManager playableManager = PS_PlayableManager.GetInstance();
		if (!playableManager)
			return;

		map<RplId, ref PS_PlayableVehicleContainer> vehicles = playableManager.GetPlayableVehicles();
		if (!vehicles)
			return;

		float now = GetGame().GetWorld().GetWorldTime();
		bool syncNeeded = now - m_fVehicleSyncTime >= VEHICLE_SYNC_PERIOD_MS;
		if (syncNeeded)
		{
			m_fVehicleSyncTime = now;
			SyncVehiclePool(vehicles, frame);
		}

		UpdateVehiclePoses(vehicles, forceShowAll);
	}

	protected void HideAllVehicleMarkers()
	{
		foreach (RplId vehicleId, PS_SpectatorMapMarkerComponent marker : m_mVehicleMarkers)
		{
			if (!marker)
				continue;

			marker.SetHiddenByFactionLock(true);
			marker.SetHiddenByFilter(true);
		}
	}

	protected void SyncVehiclePool(map<RplId, ref PS_PlayableVehicleContainer> vehicles, Widget frame)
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
		}

		foreach (RplId vehicleId, PS_PlayableVehicleContainer container : vehicles)
		{
			if (m_mVehicleMarkers.Contains(vehicleId))
				continue;

			Vehicle vehicle = ResolveVehicleEntity(vehicleId);
			if (!vehicle)
				continue; // not streamed yet, next sync retries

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

			SCR_Faction faction = ResolveVehicleFaction(vehicle, container);
			if (faction)
				marker.SetMarkerColor(faction.GetOutlineFactionColor());

			m_mVehicleMarkers.Insert(vehicleId, marker);
		}
	}

	protected void UpdateVehiclePoses(map<RplId, ref PS_PlayableVehicleContainer> vehicles, bool forceShowAll)
	{
		PS_GameModeCoop gameModeCoop = PS_GameModeCoop.Cast(GetGame().GetGameMode());
		PS_PlayableManager playableManager = PS_PlayableManager.GetInstance();

		foreach (RplId vehicleId, PS_SpectatorMapMarkerComponent marker : m_mVehicleMarkers)
		{
			if (!marker)
				continue;

			Vehicle vehicle = ResolveVehicleEntity(vehicleId);
			if (!vehicle)
			{
				marker.SetHiddenByFactionLock(true);
				continue;
			}

			bool hiddenByLock = false;
			bool hiddenByFilter = false;

			if (!forceShowAll)
			{
				PS_PlayableVehicleContainer container = null;
				if (vehicles.Contains(vehicleId))
					container = vehicles.Get(vehicleId);

				SCR_Faction faction = ResolveVehicleFaction(vehicle, container);

				if (gameModeCoop && gameModeCoop.GetSpectatorFactionLock() && faction && playableManager)
				{
					PlayerController playerController = GetGame().GetPlayerController();
					if (playerController && faction.GetFactionKey() != playableManager.GetPlayerFactionKeyRemembered(playerController.GetPlayerId()))
						hiddenByLock = true;
				}

				if (PS_SpectatorMenu.s_SpectatorMenu && faction)
				{
					PS_AlivePlayerList aliveList = PS_SpectatorMenu.s_SpectatorMenu.GetAlivePlayerList();
					if (aliveList && !aliveList.IsFactionSelected(faction))
						hiddenByFilter = true;
				}
			}

			marker.SetHiddenByFactionLock(hiddenByLock);
			marker.SetHiddenByFilter(hiddenByFilter);
			marker.SetHiddenBySettings(!PS_SpectatorSettings.Get().ShowMapIcons);

			DamageManagerComponent damageManager = DamageManagerComponent.Cast(vehicle.FindComponent(DamageManagerComponent));
			bool destroyed = damageManager && damageManager.GetState() == EDamageState.DESTROYED;
			marker.SetDeadState(destroyed);

			vector origin = vehicle.GetOrigin();
			marker.ProjectPose(origin[0], origin[2], vehicle.GetYawPitchRoll()[0]);
		}
	}

	protected Vehicle ResolveVehicleEntity(RplId vehicleId)
	{
		if (vehicleId == RplId.Invalid())
			return null;

		RplComponent rplComponent = RplComponent.Cast(Replication.FindItem(vehicleId));
		if (!rplComponent)
			return null;

		return Vehicle.Cast(rplComponent.GetEntity());
	}

	protected SCR_Faction ResolveVehicleFaction(Vehicle vehicle, PS_PlayableVehicleContainer container)
	{
		if (container)
		{
			SCR_Faction containerFaction = container.GetFaction();
			if (containerFaction)
				return containerFaction;
		}

		SCR_VehicleFactionAffiliationComponent affiliation = SCR_VehicleFactionAffiliationComponent.Cast(vehicle.FindComponent(SCR_VehicleFactionAffiliationComponent));
		if (!affiliation)
			return null;

		return SCR_Faction.Cast(affiliation.GetDefaultAffiliatedFaction());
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
