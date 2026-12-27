//------------------------------------------------------------------------------------------------
//! @brief Server-authoritative spawn marker snapshot and client map renderer for squads and vehicles.
//! Captures squad centres and world vehicles at BRIEFING and GAME transitions, replicates them
//! via compact parallel arrays (Broadcast RPC + RplSave/RplLoad for JIP), and renders through
//! PS_ManualMarkerComponent on any open SCR_MapEntity.

enum PS_ESpawnMarkerAudience
{
	ALL_FACTIONS,
	OWN_FACTION,
	OWN_AND_ALLIES
}

enum PS_ESpawnMarkerLabelFormat
{
	CALLSIGN_ONLY,
	CALLSIGN_LEADER_SLOTS
}

class PS_SpawnMarkerData
{
	vector m_vPos;
	float m_fYaw;
	string m_sImageSet;
	string m_sImageSetGlow;
	string m_sQuad;
	string m_sCallsign;
	string m_sLeader;
	int m_iOccupied;
	int m_iTotal;
	string m_sFactionKey;
	int m_iColor;
	float m_fWorldSize;
	bool m_bUseWorldScale;
	float m_fMinSize;
	int m_iZOrder;
	bool m_bIsVehicle;
}

class PS_SpawnMarkersComponentClass : SCR_BaseGameModeComponentClass
{
}

class PS_SpawnMarkersComponent : SCR_BaseGameModeComponent
{
	[Attribute("0", UIWidgets.CheckBox, "Enable automatic spawn markers snapshot on BRIEFING and GAME. Off by default; enable per mission when needed.", category: "Spawn Markers")]
	protected bool m_bEnabled;

	[Attribute("{90FBA2D8AF1358F5}scripts/WorkbenchGame/WorldEditor/MarkerMakerConfig.conf", UIWidgets.ResourceNamePicker, "Marker appearance config (PS_MarkerMakerConfig).", params: "conf", category: "Spawn Markers")]
	protected ResourceName m_MarkerMakerConfigPath;

	[Attribute("1", UIWidgets.CheckBox, "Generate markers for playable squads.", category: "Spawn Markers - Squads")]
	protected bool m_bShowSquadMarkers;

	[Attribute("2", UIWidgets.ComboBox, "Which factions can see squad spawn markers.", "", ParamEnumArray.FromEnum(PS_ESpawnMarkerAudience), category: "Spawn Markers - Squads")]
	protected PS_ESpawnMarkerAudience m_eSquadAudience;

	[Attribute("", UIWidgets.ComboBox, "Game mode states in which squad spawn markers are hidden.", "", ParamEnumArray.FromEnum(SCR_EGameModeState), category: "Spawn Markers - Squads")]
	protected ref array<SCR_EGameModeState> m_aHideSquadsOnStates;

	[Attribute("0", UIWidgets.CheckBox, "Hide squad spawn markers after freeze time ends in GAME state.", category: "Spawn Markers - Squads")]
	protected bool m_bHideSquadsAfterFreeze;

	[Attribute("0", UIWidgets.ComboBox, "Hover label format for squad spawn markers.", "", ParamEnumArray.FromEnum(PS_ESpawnMarkerLabelFormat), category: "Spawn Markers - Squads")]
	protected PS_ESpawnMarkerLabelFormat m_eSquadLabelFormat;

	[Attribute("1", UIWidgets.CheckBox, "Generate markers for vehicles in the world.", category: "Spawn Markers - Vehicles")]
	protected bool m_bShowVehicleMarkers;

	[Attribute("2", UIWidgets.ComboBox, "Which factions can see vehicle spawn markers.", "", ParamEnumArray.FromEnum(PS_ESpawnMarkerAudience), category: "Spawn Markers - Vehicles")]
	protected PS_ESpawnMarkerAudience m_eVehicleAudience;

	[Attribute("", UIWidgets.ComboBox, "Game mode states in which vehicle spawn markers are hidden.", "", ParamEnumArray.FromEnum(SCR_EGameModeState), category: "Spawn Markers - Vehicles")]
	protected ref array<SCR_EGameModeState> m_aHideVehiclesOnStates;

	[Attribute("1", UIWidgets.CheckBox, "Hide vehicle spawn markers after freeze time ends in GAME state.", category: "Spawn Markers - Vehicles")]
	protected bool m_bHideVehiclesAfterFreeze;

	[Attribute("2", UIWidgets.ComboBox, "Which factions' squads appear in the generated Squad Roster page.", "", ParamEnumArray.FromEnum(PS_ESpawnMarkerAudience), category: "Spawn Markers - Briefing Roster")]
	protected PS_ESpawnMarkerAudience m_eRosterAudience;

	protected const ResourceName MARKER_LAYOUT = "{52CA8FF5F56C6F31}UI/Map/ManualMapMarkerBase.layout";
	protected const ResourceName DESCRIPTION_PREFAB = "{3136BE42592F3B1B}PrefabsEditable/MissionDescription/EditableMissionDescription.et";

	protected const int STRIDE_STRINGS = 6;
	protected const int STRIDE_INTS = 5;
	protected const int STRIDE_FLOATS = 5;

	protected ref array<ref PS_SpawnMarkerData> m_aMarkers = {};
	protected ref map<int, vector> m_mSquadPositions = new map<int, vector>();
	protected int m_iVersion;
	protected bool m_bSuppressed;

	protected ref PS_MarkerMakerConfig m_MarkerMakerConfig;
	protected PS_MissionDescription m_RosterPage;

	// Client map drawing cache
	protected SCR_MapEntity m_MapEntity;
	protected bool m_bMapOpen;
	protected ref array<Widget> m_aWidgets = {};
	protected ref array<ref PS_SpawnMarkerData> m_aRenderData = {};
	protected int m_iBuiltVersion = -1;

	static PS_SpawnMarkersComponent GetInstance()
	{
		BaseGameMode gameMode = GetGame().GetGameMode();
		if (!gameMode)
			return null;
		return PS_SpawnMarkersComponent.Cast(gameMode.FindComponent(PS_SpawnMarkersComponent));
	}

	//! @brief Server-only suppression API for external mission randomizers (e.g. LobbyMissionModules_V1).
	void SuppressAutoMarkers_S(bool suppress)
	{
		if (!Replication.IsServer())
			return;

		m_bSuppressed = suppress;
		if (m_bSuppressed && m_aMarkers.Count() > 0)
		{
			m_aMarkers.Clear();
			BroadcastMarkers_S();
		}
	}

	override void OnPostInit(IEntity owner)
	{
		super.OnPostInit(owner);
		if (!GetGame().InPlayMode())
			return;

		GetGame().GetCallqueue().Call(SubscribeToState);
	}

	override void OnDelete(IEntity owner)
	{
		PS_GameModeCoop mode = PS_GameModeCoop.Cast(GetGame().GetGameMode());
		if (mode)
			mode.GetOnGameStateChange().Remove(OnGameStateChanged_S);

		PS_PlayableManager playableManager = PS_PlayableManager.GetInstance();
		if (playableManager)
		{
			playableManager.GetOnPlayableRegistered().Remove(OnPlayableRegistryChanged_S);
			playableManager.GetOnPlayableUnregistered().Remove(OnPlayableRegistryChanged_S);
			playableManager.GetOnPlayableChangeGroup().Remove(OnPlayableGroupChanged_S);
		}

		UnhookMapEntity_C();
		CloseOnMap_C();
		GetGame().GetCallqueue().Remove(SubscribeToState);
		GetGame().GetCallqueue().Remove(HookMapEntity_C);
		GetGame().GetCallqueue().Remove(BuildMarkers_S);
		GetGame().GetCallqueue().Remove(RefreshPreGameOrBriefing_S);
		GetGame().GetCallqueue().Remove(RefreshSquadPositions_S);

		super.OnDelete(owner);
	}

	protected void SubscribeToState()
	{
		PS_GameModeCoop mode = PS_GameModeCoop.Cast(GetGame().GetGameMode());
		if (mode)
		{
			mode.GetOnGameStateChange().Insert(OnGameStateChanged_S);
			if (Replication.IsServer())
			{
				PS_PlayableManager playableManager = PS_PlayableManager.GetInstance();
				if (playableManager)
				{
					playableManager.GetOnPlayableRegistered().Insert(OnPlayableRegistryChanged_S);
					playableManager.GetOnPlayableUnregistered().Insert(OnPlayableRegistryChanged_S);
					playableManager.GetOnPlayableChangeGroup().Insert(OnPlayableGroupChanged_S);
				}

				EnsureBriefingRosterPage_S();
				SCR_EGameModeState currentState = mode.GetState();
				if (currentState == SCR_EGameModeState.BRIEFING || currentState == SCR_EGameModeState.GAME)
					BuildMarkers_S();
				else if (currentState == SCR_EGameModeState.PREGAME)
					GetGame().GetCallqueue().CallLater(BuildMarkers_S, 200, false);

				if (currentState == SCR_EGameModeState.PREGAME || currentState == SCR_EGameModeState.BRIEFING)
					GetGame().GetCallqueue().CallLater(RefreshSquadPositions_S, 3000, true);
			}
		}

		if (RplSession.Mode() != RplMode.Dedicated)
			HookMapEntity_C();
	}

	protected void EnsureBriefingRosterPage_S()
	{
		PS_GameModeCoop mode = PS_GameModeCoop.Cast(GetGame().GetGameMode());
		if (!mode || !mode.IsBriefingSquadRosterEnabled() || !Replication.IsServer() || m_RosterPage)
			return;

		Resource descResource = Resource.Load(DESCRIPTION_PREFAB);
		if (!descResource || !descResource.IsValid())
			return;

		m_RosterPage = PS_MissionDescription.Cast(GetGame().SpawnEntityPrefab(descResource));
		if (!m_RosterPage)
			return;

		m_RosterPage.SetTitle("#PS-Description_HeaderSquadRoster");
		m_RosterPage.SetShowForAnyFaction(true);
		m_RosterPage.SetVisibleForEmptyFaction(true);
		m_RosterPage.SetAutoSquadRosterPage(true);
		m_RosterPage.SetOrder(mode.GetSquadRosterPageOrder());
		m_RosterPage.RegisterToDescriptionManager();
	}

	protected void OnGameStateChanged_S(int state)
	{
		if (!Replication.IsServer())
			return;

		SCR_EGameModeState s = state;
		if (s == SCR_EGameModeState.PREGAME || s == SCR_EGameModeState.BRIEFING || s == SCR_EGameModeState.GAME)
		{
			GetGame().GetCallqueue().Remove(BuildMarkers_S);
			GetGame().GetCallqueue().Remove(RefreshPreGameOrBriefing_S);
			GetGame().GetCallqueue().Remove(RefreshSquadPositions_S);
			BuildMarkers_S();
			if (s == SCR_EGameModeState.PREGAME || s == SCR_EGameModeState.BRIEFING)
				GetGame().GetCallqueue().CallLater(RefreshSquadPositions_S, 3000, true);
		}
		else
		{
			GetGame().GetCallqueue().Remove(RefreshSquadPositions_S);
		}
	}

	protected void OnPlayableRegistryChanged_S(RplId id, PS_PlayableContainer playableContainer)
	{
		ScheduleSquadRefresh_S();
	}

	protected void OnPlayableGroupChanged_S(RplId id, PS_PlayableContainer playableContainer, SCR_AIGroup aiGroup)
	{
		ScheduleSquadRefresh_S();
	}

	protected void ScheduleSquadRefresh_S()
	{
		if (!Replication.IsServer() || !GetGame() || !GetGame().GetCallqueue())
			return;

		GetGame().GetCallqueue().Remove(RefreshPreGameOrBriefing_S);
		GetGame().GetCallqueue().CallLater(RefreshPreGameOrBriefing_S, 200, false);
	}

	protected void RefreshPreGameOrBriefing_S()
	{
		if (!Replication.IsServer())
			return;

		PS_GameModeCoop mode = PS_GameModeCoop.Cast(GetGame().GetGameMode());
		if (!mode)
			return;

		SCR_EGameModeState s = mode.GetState();
		if (s != SCR_EGameModeState.PREGAME && s != SCR_EGameModeState.SLOTSELECTION && s != SCR_EGameModeState.BRIEFING)
			return;

		if ((s == SCR_EGameModeState.PREGAME || s == SCR_EGameModeState.BRIEFING) && m_bEnabled && !m_bSuppressed)
			BuildMarkers_S();
		else
			RefreshSquadPositions_S();
	}

	// ---------------------------------------------------------------------------------------------
	// Server snapshot generation
	// ---------------------------------------------------------------------------------------------

	void BuildMarkers_S()
	{
		if (!Replication.IsServer())
			return;

		PS_PlayableManager playableManager = PS_PlayableManager.GetInstance();
		if (playableManager)
		{
			BuildSquadPositions_S(playableManager);
			BroadcastSquadPositions_S();
		}

		m_aMarkers.Clear();

		if (!m_bEnabled || m_bSuppressed)
		{
			BroadcastMarkers_S();
			return;
		}

		if (!LoadMarkerConfig())
		{
			BroadcastMarkers_S();
			return;
		}

		if (playableManager && m_bShowSquadMarkers)
			BuildSquadMarkers_S(playableManager);

		if (m_bShowVehicleMarkers)
			BuildVehicleMarkers_S(playableManager);

		BroadcastMarkers_S();
	}

	protected bool BuildSquadPositions_S(notnull PS_PlayableManager playableManager)
	{
		map<RplId, ref PS_PlayableContainer> playables = playableManager.GetPlayables();
		if (!playables)
			return false;

		ref map<int, vector> aliveSums = new map<int, vector>();
		ref map<int, int> aliveCounts = new map<int, int>();
		ref map<int, vector> anySums = new map<int, vector>();
		ref map<int, int> anyCounts = new map<int, int>();
		array<int> groupIds = {};

		foreach (RplId pid, PS_PlayableContainer slot : playables)
		{
			if (!slot)
				continue;

			RplId slotId = slot.GetRplId();
			if (playableManager.GetPlayerByPlayable(slotId) == -2)
				continue;

			SCR_AIGroup group = playableManager.GetPlayerGroupByPlayable(slotId);
			if (!group)
				continue;

			PS_PlayableComponent playableComp = slot.GetPlayableComponent();
			if (!playableComp)
				continue;

			IEntity ent = playableComp.GetOwner();
			if (!ent)
				continue;

			int gid = group.GetGroupID();
			if (!anySums.Contains(gid))
			{
				anySums.Insert(gid, vector.Zero);
				anyCounts.Insert(gid, 0);
				aliveSums.Insert(gid, vector.Zero);
				aliveCounts.Insert(gid, 0);
				groupIds.Insert(gid);
			}

			vector origin = ent.GetOrigin();
			anySums[gid] = anySums[gid] + origin;
			anyCounts[gid] = anyCounts[gid] + 1;

			if (slot.GetDamageState() != EDamageState.DESTROYED)
			{
				aliveSums[gid] = aliveSums[gid] + origin;
				aliveCounts[gid] = aliveCounts[gid] + 1;
			}
		}

		ref map<int, vector> nextPositions = new map<int, vector>();
		bool changed = (groupIds.Count() != m_mSquadPositions.Count());

		foreach (int gid : groupIds)
		{
			vector centre;
			int aCount = aliveCounts[gid];
			if (aCount > 0)
				centre = aliveSums[gid] / aCount;
			else
				centre = anySums[gid] / anyCounts[gid];

			vector flatPos = Vector(centre[0], 0, centre[2]);
			nextPositions.Insert(gid, flatPos);

			if (!changed)
			{
				if (!m_mSquadPositions.Contains(gid))
					changed = true;
				else if (vector.DistanceSqXZ(m_mSquadPositions[gid], flatPos) > 225.0)
					changed = true;
			}
		}

		m_mSquadPositions = nextPositions;
		return changed;
	}

	protected void RefreshSquadPositions_S()
	{
		if (!Replication.IsServer())
			return;

		PS_PlayableManager playableManager = PS_PlayableManager.GetInstance();
		if (!playableManager)
			return;

		if (BuildSquadPositions_S(playableManager))
			BroadcastSquadPositions_S();
	}

	protected bool LoadMarkerConfig()
	{
		if (m_MarkerMakerConfig)
			return true;

		if (m_MarkerMakerConfigPath == "")
			return false;

		Managed m = SCR_BaseContainerTools.CreateInstanceFromPrefab(m_MarkerMakerConfigPath);
		m_MarkerMakerConfig = PS_MarkerMakerConfig.Cast(m);
		return m_MarkerMakerConfig != null;
	}

	protected void BuildSquadMarkers_S(notnull PS_PlayableManager playableManager)
	{
		map<RplId, ref PS_PlayableContainer> playables = playableManager.GetPlayables();
		if (!playables)
			return;

		array<string> doneGroups = {};

		foreach (RplId seedId, PS_PlayableContainer seed : playables)
		{
			if (!seed || seed.GetDamageState() == EDamageState.DESTROYED)
				continue;

			int seedPlayerId = playableManager.GetPlayerByPlayable(seedId);
			if (seedPlayerId == -2)
				continue;

			SCR_AIGroup seedGroup = playableManager.GetPlayerGroupByPlayable(seedId);
			if (!seedGroup)
				continue;

			FactionKey factionKey = seed.GetFactionKey();
			if (factionKey == "")
				continue;

			string groupKey = string.Format("%1:%2", seedGroup.GetGroupID(), factionKey);
			if (doneGroups.Contains(groupKey))
				continue;
			doneGroups.Insert(groupKey);

			int occupied = 0;
			int total = 0;
			int posCount = 0;
			vector sum = vector.Zero;
			int leaderPlayerId = -1;

			foreach (RplId slotId, PS_PlayableContainer slot : playables)
			{
				if (!slot || slot.GetFactionKey() != factionKey)
					continue;

				int playerId = playableManager.GetPlayerByPlayable(slotId);
				if (playerId == -2)
					continue;

				SCR_AIGroup slotGroup = playableManager.GetPlayerGroupByPlayable(slotId);
				if (!slotGroup || slotGroup != seedGroup)
					continue;

				total++;
				if (playerId > 0)
				{
					occupied++;
					if (leaderPlayerId <= 0)
						leaderPlayerId = playerId;
				}

				if (slot.GetDamageState() == EDamageState.DESTROYED)
					continue;

				PS_PlayableComponent playableComp = slot.GetPlayableComponent();
				if (!playableComp)
					continue;

				IEntity ent = playableComp.GetOwner();
				if (ent)
				{
					sum += ent.GetOrigin();
					posCount++;
				}
			}

			if (posCount == 0)
				continue;

			int companyIdx = 0;
			int platoonIdx = 0;
			int squadIdx = 0;
			string callsign = ResolveGroupCallsign(seedGroup, companyIdx, platoonIdx, squadIdx);

			PS_ManualMarkerConfig cfg = ResolveFactionMarkerConfig(factionKey);

			string imageSet;
			string imageSetGlow;
			string quad;
			int packedColor;
			float worldSize;
			bool useWorldScale;
			float minSize;
			int zOrder;

			string groupImageSet = seedGroup.GetSquadMarkerImageSet();
			string groupQuad = seedGroup.GetSquadMarkerQuad();
			string groupGlow = seedGroup.GetSquadMarkerImageSetGlow();

			if (cfg)
			{
				quad = cfg.m_sQuadName;
				imageSet = cfg.m_sImageSet;
				imageSetGlow = cfg.m_sImageSetGlow;
				if (cfg.m_MarkerColor)
					packedColor = cfg.m_MarkerColor.PackToInt();
				else
					packedColor = Color.White.PackToInt();
				worldSize = cfg.m_fWorldSize;
				useWorldScale = cfg.m_bUseWorldScale;
				minSize = cfg.m_fMinSize;
				zOrder = cfg.m_iZOrder;
			}
			else
			{
				ResolveFallbackSquadAppearance(seedGroup, imageSet, imageSetGlow);
				quad = "undefined";
				packedColor = Color.White.PackToInt();
				worldSize = 50;
				useWorldScale = false;
				minSize = 0;
				zOrder = 10;
			}

			if (groupImageSet != "")
				imageSet = groupImageSet;

			if (groupQuad != "" && groupQuad != "undefined")
				quad = groupQuad;
			else if (quad == "")
				quad = "undefined";

			if (groupGlow != "")
				imageSetGlow = groupGlow;

			vector centre = sum / posCount;

			PS_SpawnMarkerData data = new PS_SpawnMarkerData();
			data.m_vPos = Vector(centre[0], 0, centre[2]);
			data.m_fYaw = 90;
			data.m_sImageSet = imageSet;
			data.m_sImageSetGlow = imageSetGlow;
			data.m_sQuad = quad;
			data.m_sCallsign = callsign;
			if (leaderPlayerId > 0)
				data.m_sLeader = playableManager.GetPlayerName(leaderPlayerId);
			else
				data.m_sLeader = "";
			data.m_iOccupied = occupied;
			data.m_iTotal = total;
			data.m_sFactionKey = factionKey;
			data.m_iColor = packedColor;
			data.m_fWorldSize = worldSize;
			data.m_bUseWorldScale = useWorldScale;
			data.m_fMinSize = minSize;
			data.m_iZOrder = zOrder;
			data.m_bIsVehicle = false;

			m_aMarkers.Insert(data);
		}
	}

	string ResolveGroupCallsign(notnull SCR_AIGroup group, out int companyIdx, out int platoonIdx, out int squadIdx)
	{
		companyIdx = 0;
		platoonIdx = 0;
		squadIdx = 0;

		string callsign = "";
		PS_GroupCallsignAssigner callSignAssigner = PS_GroupCallsignAssigner.Cast(group.FindComponent(PS_GroupCallsignAssigner));
		SCR_Faction faction = SCR_Faction.Cast(group.GetFaction());
		if (callSignAssigner && faction)
		{
			callSignAssigner.GetCallsign(companyIdx, platoonIdx, squadIdx);
			SCR_FactionCallsignInfo callsignInfo = faction.GetCallsignInfo();
			if (callsignInfo)
			{
				string company = callsignInfo.GetCompanyCallsignName(companyIdx);
				string platoon = callsignInfo.GetPlatoonCallsignName(platoonIdx);
				string squad = callsignInfo.GetSquadCallsignName(squadIdx);
				string format = callsignInfo.GetCallsignFormat(false);
				callsign = WidgetManager.Translate(format, company, platoon, squad, "");
			}
		}

		if (callsign == "")
			callsign = PS_GroupHelper.GetGroupName(group);

		string customName = group.GetCustomName();
		if (customName != "")
			callsign = "(" + customName + ") " + callsign;

		return callsign;
	}

	protected PS_ManualMarkerConfig ResolveFactionMarkerConfig(FactionKey factionKey)
	{
		if (!m_MarkerMakerConfig)
			return null;

		if (m_MarkerMakerConfig.m_mFactionsManualMarkerConfig)
		{
			foreach (PS_FactionManualMarkerConfig factionCfg : m_MarkerMakerConfig.m_mFactionsManualMarkerConfig)
			{
				if (factionCfg && factionCfg.m_sFactionKey == factionKey && factionCfg.m_mManualMarkerConfig)
					return factionCfg.m_mManualMarkerConfig;
			}
		}

		return null;
	}

	protected void ResolveFallbackSquadAppearance(notnull SCR_AIGroup group, out string imageSet, out string imageSetGlow)
	{
		imageSet = "{1228936E5DB30403}UI/Textures/GroupManagement/FlagIcons/GroupFlagsBlufor.imageset";
		imageSetGlow = "";

		SCR_Faction faction = SCR_Faction.Cast(group.GetFaction());
		if (!faction)
			return;

		Color c = faction.GetFactionColor();
		if (!c)
			return;

		float r = c.R();
		float g = c.G();
		float b = c.B();
		if (r >= g && r >= b && r > 0.25)
			imageSet = "{7CD99D22C7AE8195}UI/Textures/GroupManagement/FlagIcons/GroupFlagsOpfor.imageset";
		else if (g > r && g >= b && g > 0.25)
			imageSet = "{301FC1A2A46D3E0D}UI/Textures/GroupManagement/FlagIcons/GroupFlagsIndfor.imageset";
	}

	protected PS_PlayableManager m_QueryPlayableManager;

	protected void BuildVehicleMarkers_S(PS_PlayableManager playableManager)
	{
		BaseWorld world = GetGame().GetWorld();
		if (!world)
			return;

		m_QueryPlayableManager = playableManager;
		vector mins, maxs;
		world.GetBoundBox(mins, maxs);
		world.QueryEntitiesByAABB(mins, maxs, AddVehicleMarker_S, null, EQueryEntitiesFlags.ALL);
		m_QueryPlayableManager = null;
	}

	protected bool AddVehicleMarker_S(IEntity ent)
	{
		Vehicle vehicle = Vehicle.Cast(ent);
		if (!vehicle || vehicle.IsDeleted())
			return true;

		PS_PlayableVehicleContainer vehicleContainer;
		if (m_QueryPlayableManager)
		{
			RplId vehicleRplId = Replication.FindItemId(vehicle);
			if (vehicleRplId.IsValid() && m_QueryPlayableManager.m_mPlayableVehicles.Contains(vehicleRplId))
			{
				vehicleContainer = m_QueryPlayableManager.m_mPlayableVehicles[vehicleRplId];
				if (vehicleContainer && vehicleContainer.GetLock())
					return true;
			}
		}

		SCR_Faction faction = null;
		if (vehicleContainer)
			faction = vehicleContainer.GetFaction();
		if (!faction)
			faction = ResolveVehicleFaction(vehicle);

		FactionKey factionKey = "";
		Color color = Color.White;
		if (faction)
		{
			factionKey = faction.GetFactionKey();
			Color factionColor = faction.GetFactionColor();
			if (factionColor)
				color = factionColor;
		}

		PS_ManualMarkerConfig cfg = ResolveVehicleMarkerConfig(vehicle.m_eVehicleType);
		if (!cfg)
			return true;

		string name = "";
		SCR_EditableVehicleComponent editableVehicle = SCR_EditableVehicleComponent.Cast(vehicle.FindComponent(SCR_EditableVehicleComponent));
		if (editableVehicle)
		{
			SCR_UIInfo uiInfo = editableVehicle.GetInfo();
			if (uiInfo)
				name = uiInfo.GetName();
			else
				name = editableVehicle.GetDisplayName();
		}

		vector boundMin, boundMax;
		vehicle.GetBounds(boundMin, boundMax);
		float size = boundMax[0] - boundMin[0];
		float sizeZ = boundMax[2] - boundMin[2];
		if (size < sizeZ)
			size = sizeZ;

		float worldSize = size / 2.0;
		if (worldSize <= 0)
			worldSize = cfg.m_fWorldSize;

		float minSize = cfg.m_fMinSize;
		if (minSize <= 0)
			minSize = 18;

		int zOrder = cfg.m_iZOrder;
		if (zOrder <= 0)
			zOrder = 20;

		vector p = vehicle.GetOrigin();
		vector ypr = vehicle.GetYawPitchRoll();

		PS_SpawnMarkerData data = new PS_SpawnMarkerData();
		data.m_vPos = Vector(p[0], 0, p[2]);
		data.m_fYaw = ypr[0] + 90;
		data.m_sImageSet = cfg.m_sImageSet;
		data.m_sImageSetGlow = cfg.m_sImageSetGlow;
		data.m_sQuad = cfg.m_sQuadName;
		data.m_sCallsign = name;
		data.m_sLeader = "";
		data.m_iOccupied = 0;
		data.m_iTotal = 0;
		data.m_sFactionKey = factionKey;
		data.m_iColor = color.PackToInt();
		data.m_fWorldSize = worldSize;
		data.m_bUseWorldScale = true;
		data.m_fMinSize = minSize;
		data.m_iZOrder = zOrder;
		data.m_bIsVehicle = true;

		m_aMarkers.Insert(data);
		return true;
	}

	protected SCR_Faction ResolveVehicleFaction(notnull Vehicle vehicle)
	{
		if (vehicle.m_sAttachmentGroupName != "")
		{
			BaseWorld world = GetGame().GetWorld();
			if (world)
			{
				IEntity groupEnt = world.FindEntityByName(vehicle.m_sAttachmentGroupName);
				SCR_AIGroup group = SCR_AIGroup.Cast(groupEnt);
				if (group)
				{
					SCR_Faction groupFaction = SCR_Faction.Cast(group.GetFaction());
					if (groupFaction)
						return groupFaction;
				}
			}
		}

		SCR_VehicleFactionAffiliationComponent vehicleFaction = SCR_VehicleFactionAffiliationComponent.Cast(
			vehicle.FindComponent(SCR_VehicleFactionAffiliationComponent));
		if (vehicleFaction)
		{
			SCR_Faction faction = SCR_Faction.Cast(vehicleFaction.GetAffiliatedFaction());
			if (!faction)
				faction = SCR_Faction.Cast(vehicleFaction.GetDefaultAffiliatedFaction());
			if (faction)
				return faction;
		}

		FactionAffiliationComponent fallbackComp = FactionAffiliationComponent.Cast(
			vehicle.FindComponent(FactionAffiliationComponent));
		if (fallbackComp)
		{
			Faction f = fallbackComp.GetAffiliatedFaction();
			if (!f)
				f = fallbackComp.GetDefaultAffiliatedFaction();
			return SCR_Faction.Cast(f);
		}

		return null;
	}

	protected PS_ManualMarkerConfig ResolveVehicleMarkerConfig(EVehicleType vehicleType)
	{
		if (!m_MarkerMakerConfig)
			return null;

		if (m_MarkerMakerConfig.m_mVehiclesManualMarkerConfig)
		{
			foreach (PS_VehicleManualMarkerConfig vehicleCfg : m_MarkerMakerConfig.m_mVehiclesManualMarkerConfig)
			{
				if (vehicleCfg && vehicleCfg.m_iVehicleType == vehicleType && vehicleCfg.m_mManualMarkerConfig)
					return vehicleCfg.m_mManualMarkerConfig;
			}

			int truckMask = EVehicleType.TRUCK | EVehicleType.FUEL_TRUCK | EVehicleType.COMM_TRUCK | EVehicleType.SUPPLY_TRUCK | EVehicleType.REPAIR | EVehicleType.ARSENAL;
			if ((vehicleType & truckMask) != 0)
			{
				foreach (PS_VehicleManualMarkerConfig truckCfg : m_MarkerMakerConfig.m_mVehiclesManualMarkerConfig)
				{
					if (truckCfg && truckCfg.m_iVehicleType == EVehicleType.TRUCK && truckCfg.m_mManualMarkerConfig)
						return truckCfg.m_mManualMarkerConfig;
				}
			}

			foreach (PS_VehicleManualMarkerConfig maskCfg : m_MarkerMakerConfig.m_mVehiclesManualMarkerConfig)
			{
				if (maskCfg && maskCfg.m_iVehicleType != 0 && (vehicleType & maskCfg.m_iVehicleType) != 0 && maskCfg.m_mManualMarkerConfig)
					return maskCfg.m_mManualMarkerConfig;
			}
		}

		return m_MarkerMakerConfig.m_mManualMarkerConfig;
	}

	// ---------------------------------------------------------------------------------------------
	// Replication (Broadcast RPC + RplSave/RplLoad for JIP)
	// ---------------------------------------------------------------------------------------------

	protected void PackState(notnull array<string> strings, notnull array<int> ints, notnull array<float> floats)
	{
		foreach (PS_SpawnMarkerData data : m_aMarkers)
		{
			strings.Insert(data.m_sImageSet);
			strings.Insert(data.m_sImageSetGlow);
			strings.Insert(data.m_sQuad);
			strings.Insert(data.m_sCallsign);
			strings.Insert(data.m_sLeader);
			strings.Insert(data.m_sFactionKey);

			int flags = 0;
			if (data.m_bIsVehicle)
				flags |= 1;
			if (data.m_bUseWorldScale)
				flags |= 2;

			ints.Insert(data.m_iColor);
			ints.Insert(data.m_iZOrder);
			ints.Insert(flags);
			ints.Insert(data.m_iOccupied);
			ints.Insert(data.m_iTotal);

			floats.Insert(data.m_vPos[0]);
			floats.Insert(data.m_vPos[2]);
			floats.Insert(data.m_fYaw);
			floats.Insert(data.m_fWorldSize);
			floats.Insert(data.m_fMinSize);
		}
	}

	protected void ApplyState(notnull array<string> strings, notnull array<int> ints, notnull array<float> floats)
	{
		m_aMarkers.Clear();
		int count = ints.Count() / STRIDE_INTS;
		for (int i = 0; i < count; i++)
		{
			int s = i * STRIDE_STRINGS;
			int n = i * STRIDE_INTS;
			int f = i * STRIDE_FLOATS;

			PS_SpawnMarkerData data = new PS_SpawnMarkerData();
			data.m_sImageSet = strings[s];
			data.m_sImageSetGlow = strings[s + 1];
			data.m_sQuad = strings[s + 2];
			data.m_sCallsign = strings[s + 3];
			data.m_sLeader = strings[s + 4];
			data.m_sFactionKey = strings[s + 5];

			data.m_iColor = ints[n];
			data.m_iZOrder = ints[n + 1];
			int flags = ints[n + 2];
			data.m_bIsVehicle = (flags & 1) != 0;
			data.m_bUseWorldScale = (flags & 2) != 0;
			data.m_iOccupied = ints[n + 3];
			data.m_iTotal = ints[n + 4];

			data.m_vPos = Vector(floats[f], 0, floats[f + 1]);
			data.m_fYaw = floats[f + 2];
			data.m_fWorldSize = floats[f + 3];
			data.m_fMinSize = floats[f + 4];

			m_aMarkers.Insert(data);
		}

		m_iVersion++;
	}

	protected void PackSquadPositions(notnull array<int> groupIds, notnull array<float> coordsXZ)
	{
		foreach (int gid, vector pos : m_mSquadPositions)
		{
			groupIds.Insert(gid);
			coordsXZ.Insert(pos[0]);
			coordsXZ.Insert(pos[2]);
		}
	}

	protected void ApplySquadPositions(notnull array<int> groupIds, notnull array<float> coordsXZ)
	{
		m_mSquadPositions.Clear();
		int count = groupIds.Count();
		for (int i = 0; i < count; i++)
		{
			int f = i * 2;
			if (f + 1 >= coordsXZ.Count())
				break;
			m_mSquadPositions.Insert(groupIds[i], Vector(coordsXZ[f], 0, coordsXZ[f + 1]));
		}
	}

	protected void BroadcastSquadPositions_S()
	{
		array<int> groupIds = {};
		array<float> coordsXZ = {};
		PackSquadPositions(groupIds, coordsXZ);
		Rpc(RpcDo_SetSquadPositions, groupIds, coordsXZ);
	}

	[RplRpc(RplChannel.Reliable, RplRcver.Broadcast)]
	protected void RpcDo_SetSquadPositions(array<int> groupIds, array<float> coordsXZ)
	{
		ApplySquadPositions(groupIds, coordsXZ);
	}

	protected void BroadcastMarkers_S()
	{
		array<string> strings = {};
		array<int> ints = {};
		array<float> floats = {};
		PackState(strings, ints, floats);

		m_iVersion++;
		Rpc(RpcDo_SetMarkers, strings, ints, floats);
	}

	[RplRpc(RplChannel.Reliable, RplRcver.Broadcast)]
	protected void RpcDo_SetMarkers(array<string> strings, array<int> ints, array<float> floats)
	{
		ApplyState(strings, ints, floats);
	}

	override bool RplSave(ScriptBitWriter writer)
	{
		array<string> strings = {};
		array<int> ints = {};
		array<float> floats = {};
		PackState(strings, ints, floats);

		writer.WriteInt(ints.Count() / STRIDE_INTS);
		foreach (string s : strings)
		{
			writer.WriteString(s);
		}
		foreach (int i : ints)
		{
			writer.WriteInt(i);
		}
		foreach (float f : floats)
		{
			writer.WriteFloat(f);
		}

		array<int> squadIds = {};
		array<float> squadCoords = {};
		PackSquadPositions(squadIds, squadCoords);
		writer.WriteInt(squadIds.Count());
		foreach (int gid : squadIds)
		{
			writer.WriteInt(gid);
		}
		foreach (float c : squadCoords)
		{
			writer.WriteFloat(c);
		}
		return true;
	}

	override bool RplLoad(ScriptBitReader reader)
	{
		int count;
		reader.ReadInt(count);

		array<string> strings = {};
		array<int> ints = {};
		array<float> floats = {};

		for (int i = 0; i < count * STRIDE_STRINGS; i++)
		{
			string s;
			reader.ReadString(s);
			strings.Insert(s);
		}
		for (int i = 0; i < count * STRIDE_INTS; i++)
		{
			int v;
			reader.ReadInt(v);
			ints.Insert(v);
		}
		for (int i = 0; i < count * STRIDE_FLOATS; i++)
		{
			float f;
			reader.ReadFloat(f);
			floats.Insert(f);
		}

		ApplyState(strings, ints, floats);

		int squadCount;
		reader.ReadInt(squadCount);
		array<int> squadIds = {};
		array<float> squadCoords = {};
		for (int i = 0; i < squadCount; i++)
		{
			int gid;
			reader.ReadInt(gid);
			squadIds.Insert(gid);
		}
		for (int i = 0; i < squadCount * 2; i++)
		{
			float c;
			reader.ReadFloat(c);
			squadCoords.Insert(c);
		}
		ApplySquadPositions(squadIds, squadCoords);
		return true;
	}

	// ---------------------------------------------------------------------------------------------
	// Client map hooks & rendering
	// ---------------------------------------------------------------------------------------------

	protected void HookMapEntity_C()
	{
		m_MapEntity = SCR_MapEntity.GetMapInstance();
		if (!m_MapEntity)
		{
			GetGame().GetCallqueue().CallLater(HookMapEntity_C, 100);
			return;
		}

		m_MapEntity.GetOnMapOpen().Insert(OnMapOpen_C);
		m_MapEntity.GetOnMapClose().Insert(OnMapClose_C);
		m_MapEntity.GetOnMapZoom().Insert(OnMapViewChangedZoom_C);
		m_MapEntity.GetOnMapPan().Insert(OnMapViewChangedPan_C);

		if (m_MapEntity.IsOpen())
			OnMapOpen_C(null);
	}

	protected void UnhookMapEntity_C()
	{
		if (m_MapEntity)
		{
			m_MapEntity.GetOnMapOpen().Remove(OnMapOpen_C);
			m_MapEntity.GetOnMapClose().Remove(OnMapClose_C);
			m_MapEntity.GetOnMapZoom().Remove(OnMapViewChangedZoom_C);
			m_MapEntity.GetOnMapPan().Remove(OnMapViewChangedPan_C);
			m_MapEntity = null;
		}
		SetMapPostFrame_C(false);
	}

	protected void SetMapPostFrame_C(bool enabled)
	{
		IEntity owner = GetOwner();
		if (!owner)
			return;

		if (enabled)
			SetEventMask(owner, EntityEvent.POSTFRAME);
		else
			ClearEventMask(owner, EntityEvent.POSTFRAME);
	}

	protected void OnMapViewChangedPan_C(float x, float y, bool adjustedPan)
	{
		if (m_bMapOpen)
			UpdateOnMap_C();
	}

	protected void OnMapViewChangedZoom_C(float zoom)
	{
		if (m_bMapOpen)
			UpdateOnMap_C();
	}

	// PostFrame runs after SCR_MapEntity.EOnFrame so map zoom/pan values are from the current frame.
	override void EOnPostFrame(IEntity owner, float timeSlice)
	{
		if (m_bMapOpen)
			UpdateOnMap_C();
	}

	protected void OnMapOpen_C(MapConfiguration config)
	{
		m_bMapOpen = true;
		OpenOnMap_C(m_MapEntity);
		UpdateOnMap_C();
		SetMapPostFrame_C(true);
	}

	protected void OnMapClose_C(MapConfiguration config)
	{
		m_bMapOpen = false;
		SetMapPostFrame_C(false);
		CloseOnMap_C();
	}

	void OpenOnMap_C(SCR_MapEntity mapEnt)
	{
		CloseOnMap_C();
		if (!mapEnt)
			return;

		Widget mapMenuRoot = mapEnt.GetMapMenuRoot();
		if (!mapMenuRoot)
			return;

		Widget mapFrame = mapMenuRoot.FindAnyWidget(SCR_MapConstants.MAP_FRAME_NAME);
		if (!mapFrame)
			mapFrame = mapMenuRoot;
		if (!mapFrame)
			return;

		WorkspaceWidget workspace = GetGame().GetWorkspace();

		foreach (PS_SpawnMarkerData data : m_aMarkers)
		{
			Widget w = workspace.CreateWidgets(MARKER_LAYOUT, mapFrame);
			if (!w)
				continue;

			PS_ManualMarkerComponent handler = PS_ManualMarkerComponent.Cast(w.FindHandler(PS_ManualMarkerComponent));
			if (!handler)
			{
				w.RemoveFromHierarchy();
				continue;
			}

			w.SetVisible(false);
			handler.SetImage(data.m_sImageSet, data.m_sQuad);
			if (data.m_sImageSetGlow != "")
				handler.SetImageGlow(data.m_sImageSetGlow, data.m_sQuad);
			handler.SetDescription(FormatLabel(data));
			handler.SetColor(Color.FromInt(data.m_iColor));
			handler.SetOpacity(1.0);
			handler.OnMouseLeave(null, null, 0, 0);
			w.SetZOrder(data.m_iZOrder);

			m_aWidgets.Insert(w);
			m_aRenderData.Insert(data);
		}

		m_iBuiltVersion = m_iVersion;
	}

	void UpdateOnMap_C()
	{
		if (!m_bMapOpen || !m_MapEntity || !m_MapEntity.IsOpen())
			return;

		if (m_iVersion != m_iBuiltVersion)
			OpenOnMap_C(m_MapEntity);

		FactionKey localFaction = GetLocalFactionKey_C();
		PS_GameModeCoop mode = PS_GameModeCoop.Cast(GetGame().GetGameMode());

		for (int i = 0, count = m_aWidgets.Count(); i < count; i++)
		{
			Widget w = m_aWidgets[i];
			PS_SpawnMarkerData data = m_aRenderData[i];
			if (!w || !data)
				continue;

			bool show = IsVisibleNow_C(data, localFaction, mode);
			w.SetVisible(show);
			if (!show)
				continue;

			PS_ManualMarkerComponent handler = PS_ManualMarkerComponent.Cast(w.FindHandler(PS_ManualMarkerComponent));
			if (!handler)
				continue;

			handler.SetSlotWorld(data.m_vPos, Vector(data.m_fYaw, 0, 0), data.m_fWorldSize, data.m_bUseWorldScale, data.m_fMinSize);
		}
	}

	void CloseOnMap_C()
	{
		foreach (Widget w : m_aWidgets)
		{
			if (w)
				w.RemoveFromHierarchy();
		}
		m_aWidgets.Clear();
		m_aRenderData.Clear();
		m_iBuiltVersion = -1;
	}

	protected bool IsVisibleNow_C(notnull PS_SpawnMarkerData data, FactionKey localFaction, PS_GameModeCoop mode)
	{
		if (!m_bEnabled)
			return false;

		if (mode)
		{
			SCR_EGameModeState state = mode.GetState();

			if (data.m_bIsVehicle)
			{
				if (m_aHideVehiclesOnStates && m_aHideVehiclesOnStates.Contains(state))
					return false;
				if (m_bHideVehiclesAfterFreeze && state == SCR_EGameModeState.GAME && mode.IsFreezeTimeEnd())
					return false;
			}
			else
			{
				if (m_aHideSquadsOnStates && m_aHideSquadsOnStates.Contains(state))
					return false;
				if (m_bHideSquadsAfterFreeze && state == SCR_EGameModeState.GAME && mode.IsFreezeTimeEnd())
					return false;
			}
		}

		if (localFaction == "")
			return true;

		if (data.m_bIsVehicle && data.m_sFactionKey == "")
			return true;

		PS_ESpawnMarkerAudience audience;
		if (data.m_bIsVehicle)
			audience = m_eVehicleAudience;
		else
			audience = m_eSquadAudience;

		if (audience == PS_ESpawnMarkerAudience.ALL_FACTIONS)
			return true;

		if (data.m_sFactionKey == localFaction)
			return true;

		if (audience == PS_ESpawnMarkerAudience.OWN_AND_ALLIES)
		{
			if (PS_AllianceManagerComponent.CanShareMarkersBetween(data.m_sFactionKey, localFaction))
				return true;

			if (data.m_bIsVehicle)
			{
				FactionManager fm = GetGame().GetFactionManager();
				if (fm)
				{
					Faction localF = fm.GetFactionByKey(localFaction);
					Faction targetF = fm.GetFactionByKey(data.m_sFactionKey);
					if (localF && targetF && localF.IsFactionFriendly(targetF))
						return true;
				}
			}

			return false;
		}

		return false;
	}

	protected string FormatLabel(notnull PS_SpawnMarkerData data)
	{
		if (data.m_bIsVehicle)
			return data.m_sCallsign;

		if (m_eSquadLabelFormat == PS_ESpawnMarkerLabelFormat.CALLSIGN_ONLY)
			return data.m_sCallsign;

		string text = data.m_sCallsign;
		if (data.m_sLeader != "")
			text += " | " + data.m_sLeader;
		text += string.Format(" | %1/%2", data.m_iOccupied, data.m_iTotal);
		return text;
	}

	protected FactionKey GetLocalFactionKey_C()
	{
		PlayerController pc = GetGame().GetPlayerController();
		if (!pc)
			return "";

		SCR_PlayerFactionAffiliationComponent affiliation = SCR_PlayerFactionAffiliationComponent.Cast(
			pc.FindComponent(SCR_PlayerFactionAffiliationComponent));
		if (affiliation)
		{
			Faction faction = affiliation.GetAffiliatedFaction();
			if (faction)
				return faction.GetFactionKey();
		}

		PS_PlayableManager pm = PS_PlayableManager.GetInstance();
		if (pm)
		{
			FactionKey key = pm.GetPlayerFactionKey(pc.GetPlayerId());
			if (key != "")
				return key;
		}

		return "";
	}

	// ---------------------------------------------------------------------------------------------
	// Briefing squad roster markup (client-assembled from replicated slots and marker snapshot)
	// ---------------------------------------------------------------------------------------------

	bool GetSquadWorldPos_C(int groupId, out vector pos)
	{
		if (!m_mSquadPositions.Contains(groupId))
			return false;
		pos = m_mSquadPositions[groupId];
		return true;
	}

	bool GetSquadSpawnPos_C(string callsign, FactionKey factionKey, out vector pos)
	{
		foreach (PS_SpawnMarkerData data : m_aMarkers)
		{
			if (!data || data.m_bIsVehicle)
				continue;
			if (data.m_sCallsign == callsign && data.m_sFactionKey == factionKey)
			{
				pos = data.m_vPos;
				return true;
			}
		}
		return false;
	}

	bool IsSquadLinkActiveNow_C(FactionKey squadFactionKey, FactionKey viewerFactionKey)
	{
		if (!m_bEnabled || !m_bShowSquadMarkers)
			return false;

		PS_GameModeCoop mode = PS_GameModeCoop.Cast(GetGame().GetGameMode());
		if (mode)
		{
			SCR_EGameModeState state = mode.GetState();
			if (m_aHideSquadsOnStates && m_aHideSquadsOnStates.Contains(state))
				return false;
			if (m_bHideSquadsAfterFreeze && state == SCR_EGameModeState.GAME && mode.IsFreezeTimeEnd())
				return false;
		}

		return CheckAudience(squadFactionKey, viewerFactionKey, m_eSquadAudience);
	}

	protected bool CheckAudience(FactionKey targetFactionKey, FactionKey viewerFactionKey, PS_ESpawnMarkerAudience audience)
	{
		if (viewerFactionKey == "")
			return true;

		if (audience == PS_ESpawnMarkerAudience.ALL_FACTIONS)
			return true;

		if (targetFactionKey == viewerFactionKey)
			return true;

		if (audience == PS_ESpawnMarkerAudience.OWN_AND_ALLIES)
			return PS_AllianceManagerComponent.CanShareMarkersBetween(targetFactionKey, viewerFactionKey);

		return false;
	}

	protected int ResolveGroupCallsignSortKey(notnull SCR_AIGroup group)
	{
		PS_GroupCallsignAssigner callSignAssigner = PS_GroupCallsignAssigner.Cast(group.FindComponent(PS_GroupCallsignAssigner));
		if (callSignAssigner)
		{
			int companyIdx, platoonIdx, squadIdx;
			callSignAssigner.GetCallsign(companyIdx, platoonIdx, squadIdx);
			return 1000000 * companyIdx + 1000 * platoonIdx + squadIdx;
		}
		return group.GetCallsignNum();
	}

	//! @brief Builds rich-text squad roster with clickable map links for the briefing description tab.
	string BuildBriefingRosterMarkup(FactionKey viewerFactionKey)
	{
		PS_GameModeCoop mode = PS_GameModeCoop.Cast(GetGame().GetGameMode());
		if (!mode || !mode.IsBriefingSquadRosterVisible())
			return "";

		PS_PlayableManager playableManager = PS_PlayableManager.GetInstance();
		if (!playableManager)
			return "";

		array<PS_PlayableContainer> sorted = {};
		array<PS_PlayableContainer> cachedSorted = playableManager.GetPlayablesSorted();
		if (cachedSorted)
		{
			foreach (PS_PlayableContainer entry : cachedSorted)
			{
				if (entry)
					sorted.Insert(entry);
			}
		}

		map<RplId, ref PS_PlayableContainer> allPlayables = playableManager.GetPlayables();
		if (allPlayables && sorted.Count() < allPlayables.Count())
		{
			foreach (RplId pid, PS_PlayableContainer entry : allPlayables)
			{
				if (entry && !sorted.Contains(entry))
					sorted.Insert(entry);
			}
		}

		if (sorted.Count() == 0)
			return "";

		array<ref array<PS_PlayableContainer>> groupedSlots = {};
		array<SCR_AIGroup> groupRefs = {};
		array<FactionKey> groupFactions = {};
		array<string> groupKeys = {};
		array<FactionKey> factionsPresent = {};

		foreach (PS_PlayableContainer slot : sorted)
		{
			if (!slot)
				continue;

			RplId slotId = slot.GetRplId();
			int playerId = playableManager.GetPlayerByPlayable(slotId);
			if (playerId == -2)
				continue;

			FactionKey slotFaction = slot.GetFactionKey();
			if (slotFaction == "")
				continue;

			if (!CheckAudience(slotFaction, viewerFactionKey, m_eRosterAudience))
				continue;

			SCR_AIGroup group = playableManager.GetPlayerGroupByPlayable(slotId);
			if (!group)
				continue;

			string key = string.Format("%1:%2", group.GetGroupID(), slotFaction);
			int idx = groupKeys.Find(key);
			if (idx < 0)
			{
				idx = groupKeys.Count();
				groupKeys.Insert(key);
				groupRefs.Insert(group);
				groupFactions.Insert(slotFaction);
				groupedSlots.Insert(new array<PS_PlayableContainer>());

				if (!factionsPresent.Contains(slotFaction))
					factionsPresent.Insert(slotFaction);
			}

			groupedSlots[idx].Insert(slot);
		}

		if (groupKeys.Count() == 0)
			return "";

		int gCount = groupKeys.Count();
		array<int> order = {};
		array<int> groupFactionOrder = {};
		array<int> groupCallsigns = {};
		array<int> groupIds = {};
		for (int i = 0; i < gCount; i++)
		{
			order.Insert(i);
			groupFactionOrder.Insert(factionsPresent.Find(groupFactions[i]));
			groupCallsigns.Insert(ResolveGroupCallsignSortKey(groupRefs[i]));
			groupIds.Insert(groupRefs[i].GetGroupID());
		}

		for (int i = 1; i < gCount; i++)
		{
			int keyIdx = order[i];
			int keyFaction = groupFactionOrder[keyIdx];
			int keyCallsign = groupCallsigns[keyIdx];
			int keyGroupId = groupIds[keyIdx];
			int j = i - 1;
			while (j >= 0)
			{
				int cmpIdx = order[j];
				bool shouldSwap = false;
				if (groupFactionOrder[cmpIdx] != keyFaction)
					shouldSwap = groupFactionOrder[cmpIdx] > keyFaction;
				else if (groupCallsigns[cmpIdx] != keyCallsign)
					shouldSwap = groupCallsigns[cmpIdx] > keyCallsign;
				else
					shouldSwap = groupIds[cmpIdx] > keyGroupId;

				if (!shouldSwap)
					break;

				order[j + 1] = cmpIdx;
				j--;
			}
			order[j + 1] = keyIdx;
		}

		string COL_SQUAD = "226,167,79,255";
		string COL_SEP = "150,150,150,255";
		string COL_EMPTY = "120,120,120,255";

		bool showFactionHeaders = factionsPresent.Count() > 1;
		SCR_FactionManager factionMgr = SCR_FactionManager.Cast(GetGame().GetFactionManager());
		FactionKey lastFaction = "";
		string text = "";

		for (int i = 0; i < gCount; i++)
		{
			int g = order[i];
			SCR_AIGroup group = groupRefs[g];
			FactionKey groupFaction = groupFactions[g];
			array<PS_PlayableContainer> slots = groupedSlots[g];

			if (showFactionHeaders && groupFaction != lastFaction)
			{
				lastFaction = groupFaction;
				string factionTitle = groupFaction;
				if (factionMgr)
				{
					Faction f = factionMgr.GetFactionByKey(groupFaction);
					if (f && f.GetFactionName() != "")
						factionTitle = WidgetManager.Translate(f.GetFactionName());
				}
				if (text != "")
					text += "<hr/>";
				text += string.Format("<h>%1</h>", factionTitle);
			}

			int companyIdx, platoonIdx, squadIdx;
			string callsign = ResolveGroupCallsign(group, companyIdx, platoonIdx, squadIdx);
			if (callsign == "")
				callsign = WidgetManager.Translate("#PS-Roster_SquadFallback");

			string body = "";
			foreach (PS_PlayableContainer s : slots)
			{
				string roleName = WidgetManager.Translate(s.GetName());
				if (roleName == "")
					roleName = WidgetManager.Translate(s.GetRoleName());

				int pId = playableManager.GetPlayerByPlayable(s.GetRplId());
				if (pId <= 0 && s.GetDamageState() == EDamageState.DESTROYED)
					pId = playableManager.GetPlayerByPlayableRemembered(s.GetRplId());

				if (pId > 0)
				{
					string playerName = playableManager.GetPlayerName(pId);
					if (playerName == "")
						playerName = WidgetManager.Translate("#PS-Roster_PlayerFallback", pId);

					body += string.Format("  %1<color=%2> - </color>%3<br/>", roleName, COL_SEP, playerName);
				}
				else
				{
					body += string.Format("<color=%1>  %2 - %3</color><br/>", COL_EMPTY, roleName, WidgetManager.Translate("#PS-Roster_EmptySlot"));
				}
			}

			string header;
			if (mode.GetState() == SCR_EGameModeState.GAME)
				header = string.Format("<color=%1>%2</color>", COL_SQUAD, callsign);
			else
				header = string.Format("<link=squad:%1>%2</link>", group.GetGroupID(), callsign);

			text += header + "<gap/>" + body + "<br/>";
		}

		return text;
	}
}
