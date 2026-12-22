/**
 * @brief Serialized map marker entry inside a saved briefing plan.
 * @note Only player-placed markers (PLACED_CUSTOM / PLACED_MILITARY) are persisted.
 */
class PS_BriefingPlanMarkerData : JsonApiStruct
{
	int m_eType;
	int m_iConfigID;
	int m_iFlags;
	int m_iPosWorldX;
	int m_iPosWorldY;
	int m_iColorEntry;
	int m_iIconEntry;
	int m_iRotation;
	string m_sCustomText;
	bool m_bIsTimestampVisible;

	void PS_BriefingPlanMarkerData()
	{
		RegAll();
	}

	static PS_BriefingPlanMarkerData FromMarker(notnull SCR_MapMarkerBase marker)
	{
		PS_BriefingPlanMarkerData data = new PS_BriefingPlanMarkerData();
		data.m_eType = marker.GetType();
		data.m_iConfigID = marker.GetMarkerConfigID();
		data.m_iFlags = marker.GetFlags();

		int pos[2];
		marker.GetWorldPos(pos);
		data.m_iPosWorldX = pos[0];
		data.m_iPosWorldY = pos[1];

		data.m_iColorEntry = marker.GetColorEntry();
		data.m_iIconEntry = marker.GetIconEntry();
		data.m_iRotation = marker.GetRotation();
		data.m_sCustomText = marker.GetCustomText();
		data.m_bIsTimestampVisible = marker.IsTimestampVisible();
		return data;
	}

	PS_BriefingPlanMarkerData CopyData()
	{
		PS_BriefingPlanMarkerData copy = new PS_BriefingPlanMarkerData();
		copy.m_eType = m_eType;
		copy.m_iConfigID = m_iConfigID;
		copy.m_iFlags = m_iFlags;
		copy.m_iPosWorldX = m_iPosWorldX;
		copy.m_iPosWorldY = m_iPosWorldY;
		copy.m_iColorEntry = m_iColorEntry;
		copy.m_iIconEntry = m_iIconEntry;
		copy.m_iRotation = m_iRotation;
		copy.m_sCustomText = m_sCustomText;
		copy.m_bIsTimestampVisible = m_bIsTimestampVisible;
		return copy;
	}

	bool IsValidType()
	{
		return m_eType == SCR_EMapMarkerType.PLACED_CUSTOM || m_eType == SCR_EMapMarkerType.PLACED_MILITARY;
	}

	SCR_MapMarkerBase ToMarker(bool includeFactionFlags)
	{
		if (!IsValidType())
			return null;

		SCR_MapMarkerBase marker = new SCR_MapMarkerBase();
		marker.SetType(m_eType);
		marker.SetMarkerConfigID(m_iConfigID);
		marker.SetFlags(m_iFlags);
		marker.SetWorldPos(m_iPosWorldX, m_iPosWorldY);
		marker.SetColorEntry(m_iColorEntry);
		marker.SetIconEntry(m_iIconEntry);
		marker.SetRotation(m_iRotation);
		marker.SetCustomText(m_sCustomText);
		marker.SetTimestampVisibility(m_bIsTimestampVisible);

		if (m_bIsTimestampVisible)
		{
			ChimeraWorld world = GetGame().GetWorld();
			if (world)
				marker.SetTimestamp(world.GetServerTimestamp());
		}

		marker.SetMarkerFactionFlags(0);
		if (includeFactionFlags)
		{
			FactionManager factionManager = GetGame().GetFactionManager();
			PlayerController pc = GetGame().GetPlayerController();
			if (factionManager && pc)
			{
				Faction faction = SCR_FactionManager.SGetPlayerFaction(pc.GetPlayerId());
				if (faction)
					marker.AddMarkerFactionFlags(factionManager.GetFactionIndex(faction));
			}
		}

		return marker;
	}
}

//! Addon-neutral DTO for a PodvalMapLines polyline inside a saved briefing plan.
class PS_BriefingPlanLineData : JsonApiStruct
{
	int m_iVisibility;
	int m_iColor;
	int m_iWidthIndex;
	int m_iOpacityIndex;
	string m_sTitle;
	ref array<int> m_aPoints = {};

	void PS_BriefingPlanLineData()
	{
		RegAll();
	}

	PS_BriefingPlanLineData CopyData()
	{
		PS_BriefingPlanLineData copy = new PS_BriefingPlanLineData();
		copy.m_iVisibility = m_iVisibility;
		copy.m_iColor = m_iColor;
		copy.m_iWidthIndex = m_iWidthIndex;
		copy.m_iOpacityIndex = m_iOpacityIndex;
		copy.m_sTitle = m_sTitle;
		if (m_aPoints)
			copy.m_aPoints.Copy(m_aPoints);
		return copy;
	}

	bool SanitizeAndValidate()
	{
		if (!m_aPoints || m_aPoints.Count() < 4 || m_aPoints.Count() % 2 != 0 || m_aPoints.Count() > 256)
			return false;

		if (m_iVisibility < 0 || m_iVisibility > 2)
			m_iVisibility = 2;
		if (m_iColor < 0)
			m_iColor = 0;
		if (m_iWidthIndex < 0)
			m_iWidthIndex = 0;
		else if (m_iWidthIndex > 4)
			m_iWidthIndex = 4;
		if (m_iOpacityIndex < 0)
			m_iOpacityIndex = 0;
		else if (m_iOpacityIndex > 3)
			m_iOpacityIndex = 3;

		m_sTitle = PS_BriefingPlansStore.SanitizeSingleLine(m_sTitle, 48, true);
		return true;
	}
}

//! Single saved tactical plan bound to a specific mission key.
class PS_BriefingPlanEntry : JsonApiStruct
{
	int m_iFormatVersion = 1;
	string m_sMissionKey;
	string m_sName;
	ref array<ref PS_BriefingPlanMarkerData> m_aMarkers = {};
	ref array<ref PS_BriefingPlanLineData> m_aLines = {};

	void PS_BriefingPlanEntry()
	{
		RegAll();
	}

	int GetMarkerCount()
	{
		if (!m_aMarkers)
			return 0;
		return m_aMarkers.Count();
	}

	int GetLineCount()
	{
		if (!m_aLines)
			return 0;
		return m_aLines.Count();
	}

	PS_BriefingPlanEntry CopyData()
	{
		PS_BriefingPlanEntry copy = new PS_BriefingPlanEntry();
		copy.m_iFormatVersion = m_iFormatVersion;
		copy.m_sMissionKey = m_sMissionKey;
		copy.m_sName = m_sName;

		if (m_aMarkers)
		{
			foreach (PS_BriefingPlanMarkerData marker : m_aMarkers)
			{
				if (marker)
					copy.m_aMarkers.Insert(marker.CopyData());
			}
		}

		if (m_aLines)
		{
			foreach (PS_BriefingPlanLineData line : m_aLines)
			{
				if (line)
					copy.m_aLines.Insert(line.CopyData());
			}
		}

		return copy;
	}

	void Sanitize()
	{
		if (m_iFormatVersion <= 0)
			m_iFormatVersion = 1;

		m_sMissionKey = PS_BriefingPlansStore.SanitizeSingleLine(m_sMissionKey, 256, false);
		m_sName = PS_BriefingPlansStore.SanitizeSingleLine(m_sName, PS_BriefingPlansStore.MAX_PLAN_NAME_LENGTH, false);

		if (!m_aMarkers)
			m_aMarkers = {};
		for (int i = m_aMarkers.Count() - 1; i >= 0; i--)
		{
			PS_BriefingPlanMarkerData marker = m_aMarkers[i];
			if (!marker || !marker.IsValidType())
				m_aMarkers.RemoveOrdered(i);
		}
		if (m_aMarkers.Count() > PS_BriefingPlansStore.MAX_MARKERS_PER_PLAN)
			m_aMarkers.Resize(PS_BriefingPlansStore.MAX_MARKERS_PER_PLAN);

		if (!m_aLines)
			m_aLines = {};
		for (int j = m_aLines.Count() - 1; j >= 0; j--)
		{
			PS_BriefingPlanLineData line = m_aLines[j];
			if (!line || !line.SanitizeAndValidate())
				m_aLines.RemoveOrdered(j);
		}
		if (m_aLines.Count() > PS_BriefingPlansStore.MAX_LINES_PER_PLAN)
			m_aLines.Resize(PS_BriefingPlansStore.MAX_LINES_PER_PLAN);
	}
}

//! Root JSON container stored in $profile:PS_SavedPlans.json.
class PS_BriefingPlansConfig : JsonApiStruct
{
	int m_iFormatVersion = 1;
	ref array<ref PS_BriefingPlanEntry> m_aPlans = {};

	void PS_BriefingPlansConfig()
	{
		RegAll();
	}
}

//! Client-side storage and clipboard serialization for saved briefing plans.
class PS_BriefingPlansStore
{
	protected static const string PLANS_FILE = "$profile:PS_SavedPlans.json";
	static const int CURRENT_FORMAT_VERSION = 1;
	static const int MAX_PLAN_NAME_LENGTH = 48;
	static const int MAX_MARKERS_PER_PLAN = 100;
	static const int MAX_LINES_PER_PLAN = 100;

	protected static ref PS_BriefingPlansStore s_Instance;
	protected ref PS_BriefingPlansConfig m_Config = new PS_BriefingPlansConfig();
	protected bool m_bLoaded;

	static PS_BriefingPlansStore Get()
	{
		if (!s_Instance)
		{
			s_Instance = new PS_BriefingPlansStore();
			s_Instance.Load();
		}

		return s_Instance;
	}

	static string SanitizeSingleLine(string raw, int maxLength, bool stripAngleBrackets)
	{
		if (raw.IsEmpty())
			return string.Empty;

		string text = raw.Trim();
		text.Replace("\r", " ");
		text.Replace("\n", " ");
		if (stripAngleBrackets)
		{
			text.Replace("<", "");
			text.Replace(">", "");
		}
		text = text.Trim();
		if (maxLength > 0 && text.Length() > maxLength)
			text = text.Substring(0, maxLength);
		return text;
	}

	//! Builds a mission key from SCR_MissionHeader.m_sName and normalized world path (without resource GUID).
	static string GetCurrentMissionKey()
	{
		string missionName;
		SCR_MissionHeader header = SCR_MissionHeader.Cast(GetGame().GetMissionHeader());
		if (header)
			missionName = SanitizeSingleLine(header.m_sName, 128, false);
		if (missionName.IsEmpty())
			missionName = "UnknownMission";

		string worldPath = GetGame().GetWorldFile();
		int closeBrace = worldPath.IndexOf("}");
		if (closeBrace >= 0 && closeBrace + 1 < worldPath.Length())
			worldPath = worldPath.Substring(closeBrace + 1, worldPath.Length() - closeBrace - 1);
		worldPath.ToLower();
		worldPath = SanitizeSingleLine(worldPath, 128, false);

		return missionName + "|" + worldPath;
	}

	void Load()
	{
		m_bLoaded = true;
		m_Config = new PS_BriefingPlansConfig();

		JsonLoadContext loadContext = new JsonLoadContext();
		if (!loadContext.LoadFromFile(PLANS_FILE))
			return;

		PS_BriefingPlansConfig loaded = new PS_BriefingPlansConfig();
		if (!loadContext.ReadValue("", loaded))
		{
			Print(string.Format("[PS_BriefingPlans] saved file %1 is unreadable, starting empty", PLANS_FILE), LogLevel.WARNING);
			return;
		}

		if (loaded.m_aPlans)
		{
			for (int i = 0; i < loaded.m_aPlans.Count(); i++)
			{
				PS_BriefingPlanEntry entry = loaded.m_aPlans[i];
				if (!entry)
					continue;
				entry.Sanitize();
				if (entry.m_sMissionKey.IsEmpty() || entry.m_sName.IsEmpty())
					continue;
				m_Config.m_aPlans.Insert(entry);
			}
		}
	}

	void Save()
	{
		if (!m_bLoaded)
			Load();

		JsonSaveContext saveContext = new JsonSaveContext();
		if (!saveContext.WriteValue("", m_Config))
		{
			Print(string.Format("[PS_BriefingPlans] failed to serialize %1", PLANS_FILE), LogLevel.ERROR);
			return;
		}
		if (!saveContext.SaveToFile(PLANS_FILE))
			Print(string.Format("[PS_BriefingPlans] failed to write %1", PLANS_FILE), LogLevel.ERROR);
	}

	void GetPlansForCurrentMission(out notnull array<PS_BriefingPlanEntry> outPlans)
	{
		outPlans.Clear();
		if (!m_bLoaded)
			Load();

		string key = GetCurrentMissionKey();
		foreach (PS_BriefingPlanEntry entry : m_Config.m_aPlans)
		{
			if (entry && entry.m_sMissionKey == key)
				outPlans.Insert(entry);
		}
	}

	PS_BriefingPlanEntry FindPlan(string missionKey, string name)
	{
		if (!m_bLoaded)
			Load();

		foreach (PS_BriefingPlanEntry entry : m_Config.m_aPlans)
		{
			if (entry && entry.m_sMissionKey == missionKey && entry.m_sName == name)
				return entry;
		}
		return null;
	}

	string MakeUniqueName(string missionKey, string baseName)
	{
		string cleanBase = SanitizeSingleLine(baseName, MAX_PLAN_NAME_LENGTH, false);
		if (cleanBase.IsEmpty())
			cleanBase = WidgetManager.Translate("#PS-Briefing_PlansDefaultName");
		cleanBase = SanitizeSingleLine(cleanBase, MAX_PLAN_NAME_LENGTH, false);
		if (cleanBase.IsEmpty())
			cleanBase = "Plan";

		if (!FindPlan(missionKey, cleanBase))
			return cleanBase;

		for (int suffix = 2; suffix < 1000; suffix++)
		{
			string suffixStr = string.Format(" (%1)", suffix);
			int maxPrefixLen = MAX_PLAN_NAME_LENGTH - suffixStr.Length();
			string prefix = cleanBase;
			if (maxPrefixLen > 0 && prefix.Length() > maxPrefixLen)
				prefix = prefix.Substring(0, maxPrefixLen);

			string candidate = prefix + suffixStr;
			if (!FindPlan(missionKey, candidate))
				return candidate;
		}

		return cleanBase;
	}

	bool SaveNewPlan(string rawName, notnull array<ref PS_BriefingPlanMarkerData> markers, notnull array<ref PS_BriefingPlanLineData> lines, out PS_BriefingPlanEntry outCreated)
	{
		outCreated = null;
		if (markers.IsEmpty() && lines.IsEmpty())
			return false;

		if (!m_bLoaded)
			Load();

		string key = GetCurrentMissionKey();
		string name = MakeUniqueName(key, rawName);

		PS_BriefingPlanEntry entry = new PS_BriefingPlanEntry();
		entry.m_iFormatVersion = CURRENT_FORMAT_VERSION;
		entry.m_sMissionKey = key;
		entry.m_sName = name;

		foreach (PS_BriefingPlanMarkerData marker : markers)
		{
			if (marker)
				entry.m_aMarkers.Insert(marker.CopyData());
		}
		foreach (PS_BriefingPlanLineData line : lines)
		{
			if (line)
				entry.m_aLines.Insert(line.CopyData());
		}

		entry.Sanitize();
		m_Config.m_aPlans.Insert(entry);
		Save();
		outCreated = entry;
		return true;
	}

	bool OverwritePlan(notnull PS_BriefingPlanEntry target, notnull array<ref PS_BriefingPlanMarkerData> markers, notnull array<ref PS_BriefingPlanLineData> lines)
	{
		if (markers.IsEmpty() && lines.IsEmpty())
			return false;

		target.m_aMarkers.Clear();
		target.m_aLines.Clear();
		foreach (PS_BriefingPlanMarkerData marker : markers)
		{
			if (marker)
				target.m_aMarkers.Insert(marker.CopyData());
		}
		foreach (PS_BriefingPlanLineData line : lines)
		{
			if (line)
				target.m_aLines.Insert(line.CopyData());
		}

		target.Sanitize();
		Save();
		return true;
	}

	bool DeletePlan(notnull PS_BriefingPlanEntry target)
	{
		int idx = m_Config.m_aPlans.Find(target);
		if (idx < 0)
			return false;

		m_Config.m_aPlans.RemoveOrdered(idx);
		Save();
		return true;
	}

	bool ImportEntryAsNew(notnull PS_BriefingPlanEntry imported, out PS_BriefingPlanEntry outCreated)
	{
		outCreated = null;
		if (!m_bLoaded)
			Load();

		PS_BriefingPlanEntry copy = imported.CopyData();
		copy.m_sMissionKey = GetCurrentMissionKey();
		copy.m_sName = MakeUniqueName(copy.m_sMissionKey, copy.m_sName);
		copy.Sanitize();

		if (copy.GetMarkerCount() == 0 && copy.GetLineCount() == 0)
			return false;

		m_Config.m_aPlans.Insert(copy);
		Save();
		outCreated = copy;
		return true;
	}

	static string ExportPlanToJson(notnull PS_BriefingPlanEntry plan)
	{
		PS_BriefingPlanEntry copy = plan.CopyData();
		copy.Sanitize();

		JsonSaveContext saveContext = new JsonSaveContext();
		if (!saveContext.WriteValue("", copy))
			return string.Empty;

		return saveContext.SaveToString();
	}

	static bool ImportPlanFromJson(string json, string expectedMissionKey, out PS_BriefingPlanEntry outPlan, out string errorKey)
	{
		outPlan = null;
		errorKey = string.Empty;

		string trimmed = json.Trim();
		if (trimmed.IsEmpty())
		{
			errorKey = "#PS-Briefing_PlansErrorClipboardEmpty";
			return false;
		}

		JsonLoadContext loadContext = new JsonLoadContext();
		if (!loadContext.LoadFromString(trimmed))
		{
			errorKey = "#PS-Briefing_PlansErrorInvalidJson";
			return false;
		}

		PS_BriefingPlanEntry parsed = new PS_BriefingPlanEntry();
		if (!loadContext.ReadValue("", parsed))
		{
			errorKey = "#PS-Briefing_PlansErrorInvalidJson";
			return false;
		}

		parsed.Sanitize();
		if (parsed.m_iFormatVersion != CURRENT_FORMAT_VERSION || parsed.m_sMissionKey.IsEmpty())
		{
			errorKey = "#PS-Briefing_PlansErrorInvalidJson";
			return false;
		}

		if (parsed.m_sMissionKey != expectedMissionKey)
		{
			errorKey = "#PS-Briefing_PlansErrorWrongMission";
			return false;
		}

		if (parsed.GetMarkerCount() == 0 && parsed.GetLineCount() == 0)
		{
			errorKey = "#PS-Briefing_PlansErrorEmptyPlan";
			return false;
		}

		outPlan = parsed;
		return true;
	}
}
