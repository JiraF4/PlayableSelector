/**
 * @brief Resolves briefing links against the current client map and world.
 */
class PS_MapFocusHelper
{
	static const float DEFAULT_FOCUS_ZOOM = 2.5;
	static const float FOCUS_TRANSITION_TIME = 0.4;

	static void Focus(string targetSpec, float zoomOverride = 0.0)
	{
		SCR_MapEntity mapEntity = SCR_MapEntity.GetMapInstance();
		if (!mapEntity || !mapEntity.IsOpen())
			return;

		string target = targetSpec.Trim();
		float zoom = zoomOverride;
		bool isSquadTarget = target.StartsWith("squad:");
		int colon = target.LastIndexOf(":");
		if (colon >= 0 && (!isSquadTarget || colon > 5))
		{
			string zoomText = target.Substring(colon + 1, target.Length() - colon - 1);
			if (!TryParseFloat(zoomText, zoom) || zoom <= 0)
			{
				Print("[PS_MapFocusHelper] Invalid zoom in link: " + targetSpec, LogLevel.WARNING);
				return;
			}
			target = target.Substring(0, colon);
		}

		if (zoom <= 0)
			zoom = DEFAULT_FOCUS_ZOOM;

		if (target.Length() == 0)
			return;

		if (isSquadTarget)
		{
			string groupIdText = target.Substring(6, target.Length() - 6).Trim();
			int groupId = groupIdText.ToInt();
			if (groupId <= 0 && groupIdText != "0")
			{
				Print("[PS_MapFocusHelper] Invalid squad id in link: " + targetSpec, LogLevel.WARNING);
				return;
			}
			ToSquad(groupId, zoom);
			return;
		}

		if (target.Substring(0, 1) != "@")
		{
			ToEntity(target, zoom);
			return;
		}

		string coordinates = target.Substring(1, target.Length() - 1);
		int comma = coordinates.IndexOf(",");
		if (comma <= 0 || comma >= coordinates.Length() - 1 || coordinates.LastIndexOf(",") != comma)
		{
			Print("[PS_MapFocusHelper] Invalid coordinates in link: " + targetSpec, LogLevel.WARNING);
			return;
		}

		float worldX;
		float worldZ;
		if (!TryParseFloat(coordinates.Substring(0, comma), worldX) || !TryParseFloat(coordinates.Substring(comma + 1, coordinates.Length() - comma - 1), worldZ))
		{
			Print("[PS_MapFocusHelper] Invalid coordinates in link: " + targetSpec, LogLevel.WARNING);
			return;
		}

		ToCoords(worldX, worldZ, zoom);
	}

	static void ToSquad(int groupId, float zoom)
	{
		SCR_MapEntity mapEntity = SCR_MapEntity.GetMapInstance();
		if (!mapEntity || !mapEntity.IsOpen() || !GetGame() || !GetGame().GetWorld())
			return;

		SCR_GroupsManagerComponent groupsMgr = SCR_GroupsManagerComponent.GetInstance();
		if (!groupsMgr)
			return;

		SCR_AIGroup group = groupsMgr.FindGroup(groupId);
		if (!group)
		{
			Print("[PS_MapFocusHelper] No group with ID " + groupId.ToString(), LogLevel.WARNING);
			return;
		}

		vector pos = vector.Zero;
		bool found = false;

		PS_PlayableManager playableManager = PS_PlayableManager.GetInstance();
		if (playableManager)
		{
			array<PS_PlayableContainer> sorted = playableManager.GetPlayablesSorted();
			if (sorted)
			{
				vector aliveSum = vector.Zero;
				int aliveCount = 0;
				vector anySum = vector.Zero;
				int anyCount = 0;

				foreach (PS_PlayableContainer slot : sorted)
				{
					if (!slot)
						continue;

					RplId slotId = slot.GetRplId();
					if (playableManager.GetPlayerGroupByPlayable(slotId) != group)
						continue;

					PS_PlayableComponent playableComp = slot.GetPlayableComponent();
					if (!playableComp)
						continue;

					IEntity ent = playableComp.GetOwner();
					if (!ent)
						continue;

					vector origin = ent.GetOrigin();
					anySum += origin;
					anyCount++;

					if (slot.GetDamageState() != EDamageState.DESTROYED)
					{
						aliveSum += origin;
						aliveCount++;
					}
				}

				if (aliveCount > 0)
				{
					pos = aliveSum / aliveCount;
					found = true;
				}
				else if (anyCount > 0)
				{
					pos = anySum / anyCount;
					found = true;
				}
			}
		}

		if (!found)
		{
			PS_SpawnMarkersComponent spawnMarkers = PS_SpawnMarkersComponent.GetInstance();
			if (spawnMarkers && spawnMarkers.GetSquadWorldPos_C(groupId, pos))
				found = true;
		}

		if (!found)
		{
			vector groupOrigin = group.GetOrigin();
			if (groupOrigin[0] != 0 || groupOrigin[2] != 0)
			{
				pos = groupOrigin;
				found = true;
			}
		}

		if (!found)
		{
			PS_SpawnMarkersComponent spawnMarkersFallback = PS_SpawnMarkersComponent.GetInstance();
			if (spawnMarkersFallback)
			{
				Faction faction = group.GetFaction();
				FactionKey fk = "";
				if (faction)
					fk = faction.GetFactionKey();
				int cIdx, pIdx, sIdx;
				string callsign = spawnMarkersFallback.ResolveGroupCallsign(group, cIdx, pIdx, sIdx);
				if (callsign != "" && spawnMarkersFallback.GetSquadSpawnPos_C(callsign, fk, pos))
					found = true;
			}
		}

		if (!found)
		{
			Print("[PS_MapFocusHelper] Could not resolve world position for squad " + groupId.ToString(), LogLevel.WARNING);
			return;
		}

		ToCoords(pos[0], pos[2], zoom);
	}

	static void ToEntity(string entityName, float zoom)
	{
		SCR_MapEntity mapEntity = SCR_MapEntity.GetMapInstance();
		if (!mapEntity || !mapEntity.IsOpen() || !GetGame() || !GetGame().GetWorld())
			return;

		IEntity entity = GetGame().GetWorld().FindEntityByName(entityName);
		if (!entity)
		{
			Print("[PS_MapFocusHelper] No world entity named '" + entityName + "'", LogLevel.WARNING);
			return;
		}

		vector origin = entity.GetOrigin();
		ToCoords(origin[0], origin[2], zoom);
	}

	static void ToCoords(float worldX, float worldZ, float zoom)
	{
		SCR_MapEntity mapEntity = SCR_MapEntity.GetMapInstance();
		if (!mapEntity || !mapEntity.IsOpen() || !GetGame() || !GetGame().GetWorld())
			return;

		if (!IsWithinWorldBounds(worldX, worldZ))
		{
			Print("[PS_MapFocusHelper] Coordinates are outside world bounds", LogLevel.WARNING);
			return;
		}

		if (zoom <= 0)
			zoom = DEFAULT_FOCUS_ZOOM;
		zoom = Math.Clamp(zoom, mapEntity.GetMinZoom(), mapEntity.GetMaxZoom());
		mapEntity.ZoomPanSmooth(zoom, worldX, worldZ, FOCUS_TRANSITION_TIME);
	}

	protected static bool IsWithinWorldBounds(float worldX, float worldZ)
	{
		if (!GetGame() || !GetGame().GetWorld() || worldX != worldX || worldZ != worldZ)
			return false;

		vector mins;
		vector maxs;
		GetGame().GetWorld().GetBoundBox(mins, maxs);
		return worldX >= mins[0] && worldX <= maxs[0] && worldZ >= mins[2] && worldZ <= maxs[2];
	}

	// ToFloat accepts a numeric prefix; briefing coordinates must consume the whole field.
	protected static bool TryParseFloat(string text, out float value)
	{
		string number = text.Trim();
		int parsed;
		value = number.ToFloat(parsed: parsed);
		return parsed == number.Length() && parsed > 0 && value == value;
	}
}
