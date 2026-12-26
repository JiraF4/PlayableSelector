//! @brief Serializable record of one static map marker including its owning faction key.
class PS_MarkerRecord
{
	int posX;
	int posY;
	int flags;
	int configId;
	int factionFlags;
	FactionKey factionKey;
	int rotation;
	int type;
	int colorEntry;
	int iconEntry;
	string text;
	bool timestampVisible;
	float timestampAge;
	bool isDisabled;
}

class PS_MarkerData : PersistentState
{
	protected ref array<ref PS_MarkerRecord> m_aPending;

	void SetPending(array<ref PS_MarkerRecord> records)
	{
		m_aPending = records;
	}

	//! @brief Inserts restored static markers as server-owned markers once PersistenceSystem is ACTIVE.
	void HandleStateChange(EPersistenceSystemState oldState, EPersistenceSystemState newState)
	{
		if (newState != EPersistenceSystemState.ACTIVE || !m_aPending)
			return;

		SCR_PersistenceSystem scripted = SCR_PersistenceSystem.GetScriptedInstance();
		if (scripted)
			scripted.GetOnStateChanged().Remove(HandleStateChange);

		SCR_MapMarkerManagerComponent manager = SCR_MapMarkerManagerComponent.GetInstance();
		if (!manager)
			return;

		WorldTimestamp now = GetGame().GetWorld().GetTimestamp();
		FactionManager fm = GetGame().GetFactionManager();

		foreach (PS_MarkerRecord record : m_aPending)
		{
			if (!record)
				continue;

			int resolvedFlags = record.factionFlags;
			if (record.factionKey != "" && fm)
			{
				Faction f = fm.GetFactionByKey(record.factionKey);
				if (f)
				{
					int idx = fm.GetFactionIndex(f);
					if (idx >= 0)
						resolvedFlags = Math.Pow(2, idx);
				}
			}

			SCR_MapMarkerBase marker = new SCR_MapMarkerBase();
			marker.SetType(record.type);
			marker.SetWorldPos(record.posX, record.posY);
			marker.SetFlags(record.flags);
			marker.SetMarkerConfigID(record.configId);
			marker.SetMarkerOwnerID(-1);
			marker.SetMarkerFactionFlags(resolvedFlags);
			marker.SetRotation(record.rotation);
			marker.SetColorEntry(record.colorEntry);
			marker.SetIconEntry(record.iconEntry);
			marker.SetCustomText(record.text);
			marker.SetTimestampVisibility(record.timestampVisible);
			if (record.timestampVisible)
				marker.SetTimestamp(now.PlusSeconds(-record.timestampAge));

			manager.InsertStaticMarker(marker, false, true);
		}

		manager.PS_NotifyResumeMarkersChanged_S();
		Print(string.Format("[PS_Lobby] Resume: %1 map marker(s) restored", m_aPending.Count()), LogLevel.NORMAL);
		m_aPending = null;
	}
}

class PS_MarkerSerializer : ScriptedStateSerializer
{
	static const int VERSION = 1;

	override static typename GetTargetType()
	{
		return PS_MarkerData;
	}

	protected static FactionKey ResolveMarkerFactionKey(notnull SCR_MapMarkerBase marker)
	{
		int ownerId = marker.GetMarkerOwnerID();
		if (ownerId > 0)
		{
			PS_PlayableManager pm = PS_PlayableManager.GetInstance();
			if (pm)
			{
				FactionKey ownerFaction = pm.GetPlayerFactionKey(ownerId);
				if (ownerFaction == "")
					ownerFaction = pm.GetPlayerFactionKeyRemembered(ownerId);
				if (ownerFaction != "")
					return ownerFaction;
			}
		}

		int flags = marker.GetMarkerFactionFlags();
		if (flags == 0)
			return "";

		FactionManager fm = GetGame().GetFactionManager();
		if (!fm)
			return "";

		array<Faction> factions = {};
		fm.GetFactionsList(factions);
		foreach (Faction faction : factions)
		{
			if (!faction)
				continue;

			int idx = fm.GetFactionIndex(faction);
			if (idx < 0)
				continue;

			int bit = Math.Pow(2, idx);
			if ((flags & bit) != 0)
				return faction.GetFactionKey();
		}

		return "";
	}

	override ESerializeResult Serialize(notnull Managed instance, notnull SaveContext context)
	{
		SCR_MapMarkerManagerComponent manager = SCR_MapMarkerManagerComponent.GetInstance();
		if (!manager)
			return ESerializeResult.DEFAULT;

		array<SCR_MapMarkerBase> allMarkers = {};
		array<SCR_MapMarkerBase> activeMarkers = manager.GetStaticMarkers();
		if (activeMarkers)
		{
			foreach (SCR_MapMarkerBase m : activeMarkers)
			{
				if (m)
					allMarkers.Insert(m);
			}
		}

		array<SCR_MapMarkerBase> disabledMarkers = manager.GetDisabledMarkers();
		set<int> disabledIds = new set<int>();
		if (disabledMarkers)
		{
			foreach (SCR_MapMarkerBase d : disabledMarkers)
			{
				if (!d)
					continue;
				disabledIds.Insert(d.GetMarkerID());
				allMarkers.Insert(d);
			}
		}

		WorldTimestamp now = GetGame().GetWorld().GetTimestamp();
		array<ref PS_MarkerRecord> records = {};
		foreach (SCR_MapMarkerBase marker : allMarkers)
		{
			int markerId = marker.GetMarkerID();
			if (markerId == -1)
				continue;

			PS_MarkerRecord record = new PS_MarkerRecord();
			int pos[2];
			marker.GetWorldPos(pos);
			record.posX = pos[0];
			record.posY = pos[1];
			record.flags = marker.GetFlags();
			record.configId = marker.GetMarkerConfigID();
			record.factionFlags = marker.GetMarkerFactionFlags();
			record.factionKey = ResolveMarkerFactionKey(marker);
			record.rotation = marker.GetRotation();
			record.type = marker.GetType();
			record.colorEntry = marker.GetColorEntry();
			record.iconEntry = marker.GetIconEntry();
			record.text = marker.GetCustomText();
			record.timestampVisible = marker.IsTimestampVisible();
			if (record.timestampVisible)
				record.timestampAge = now.DiffSeconds(marker.GetTimestamp());
			record.isDisabled = disabledIds.Contains(markerId);

			records.Insert(record);
		}

		if (records.IsEmpty())
			return ESerializeResult.DEFAULT;

		context.WriteValue("version", VERSION);
		bool prev = context.EnableTypeDiscriminator(false);
		context.WriteValue("markers", records);
		context.EnableTypeDiscriminator(prev);
		return ESerializeResult.OK;
	}

	override bool Deserialize(notnull Managed instance, notnull LoadContext context)
	{
		PS_MarkerData state = PS_MarkerData.Cast(instance);
		if (!state)
			return true;

		int version;
		context.ReadValue("version", version);
		if (version != VERSION)
		{
			Print(string.Format("[PS_Lobby] Resume: marker record version %1 unknown, markers are dropped", version), LogLevel.WARNING);
			return true;
		}

		array<ref PS_MarkerRecord> records = {};
		bool prev = context.EnableTypeDiscriminator(false);
		context.ReadValue("markers", records);
		context.EnableTypeDiscriminator(prev);
		if (records.IsEmpty())
			return true;

		state.SetPending(records);
		SCR_PersistenceSystem scripted = SCR_PersistenceSystem.Cast(GetSystem());
		if (scripted)
			scripted.GetOnStateChanged().Insert(state.HandleStateChange);

		return true;
	}
}
