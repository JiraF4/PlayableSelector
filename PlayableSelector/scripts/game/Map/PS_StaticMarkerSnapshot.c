//! @brief Wire record for one faction-restricted static marker inside a snapshot chunk.
class PS_StaticMarkerSnapshotRecord
{
	int m_iPosWorldX;
	int m_iPosWorldY;
	int m_iMarkerID = -1;
	int m_iMarkerOwnerID = -1;
	int m_iFlags;
	int m_iConfigID = -1;
	int m_iFactionFlags;
	int m_iRotation;
	int m_eMarkerType;
	int m_iColorEntry;
	int m_iIconEntry;
	string m_sCustomText;
	bool m_bIsTimestampVisible;
	WorldTimestamp m_Timestamp;
	bool m_bIsDisabled;

	static PS_StaticMarkerSnapshotRecord FromMarker(notnull SCR_MapMarkerBase marker, bool isDisabled)
	{
		PS_StaticMarkerSnapshotRecord rec = new PS_StaticMarkerSnapshotRecord();
		int pos[2];
		marker.GetWorldPos(pos);
		rec.m_iPosWorldX = pos[0];
		rec.m_iPosWorldY = pos[1];
		rec.m_iMarkerID = marker.GetMarkerID();
		rec.m_iMarkerOwnerID = marker.GetMarkerOwnerID();
		rec.m_iFlags = marker.GetFlags();
		rec.m_iConfigID = marker.GetMarkerConfigID();
		rec.m_iFactionFlags = marker.GetMarkerFactionFlags();
		rec.m_iRotation = marker.GetRotation();
		rec.m_eMarkerType = marker.GetType();
		rec.m_iColorEntry = marker.GetColorEntry();
		rec.m_iIconEntry = marker.GetIconEntry();
		rec.m_sCustomText = marker.GetCustomText();
		rec.m_bIsTimestampVisible = marker.IsTimestampVisible();
		if (rec.m_bIsTimestampVisible)
			rec.m_Timestamp = marker.GetTimestamp();
		rec.m_bIsDisabled = isDisabled;
		return rec;
	}

	SCR_MapMarkerBase ToMarker()
	{
		SCR_MapMarkerBase marker = new SCR_MapMarkerBase();
		marker.SetType(m_eMarkerType);
		marker.SetWorldPos(m_iPosWorldX, m_iPosWorldY);
		marker.SetMarkerID(m_iMarkerID);
		marker.SetMarkerOwnerID(m_iMarkerOwnerID);
		marker.SetFlags(m_iFlags);
		marker.SetMarkerConfigID(m_iConfigID);
		marker.SetMarkerFactionFlags(m_iFactionFlags);
		marker.SetRotation(m_iRotation);
		marker.SetColorEntry(m_iColorEntry);
		marker.SetIconEntry(m_iIconEntry);
		marker.SetCustomText(m_sCustomText);
		marker.SetTimestampVisibility(m_bIsTimestampVisible);
		if (m_bIsTimestampVisible)
			marker.SetTimestamp(m_Timestamp);
		return marker;
	}
}

//! @brief Versioned snapshot chunk of restricted static markers delivered via Reliable Owner RPC.
//! @note Uses manual Extract/Inject/Encode/Decode per official SCR_PlayerLoadoutData pattern.
class PS_StaticMarkerSnapshotChunk
{
	static const int MAX_RECORDS_PER_CHUNK = 16;

	int m_iGeneration;
	int m_iRevision;
	int m_iChunkIndex;
	int m_iChunkCount;
	ref array<ref PS_StaticMarkerSnapshotRecord> m_aRecords = {};

	static bool Extract(PS_StaticMarkerSnapshotChunk instance, ScriptCtx ctx, SSnapSerializerBase snapshot)
	{
		int generation = instance.m_iGeneration;
		int revision = instance.m_iRevision;
		int chunkIndex = instance.m_iChunkIndex;
		int chunkCount = instance.m_iChunkCount;
		snapshot.SerializeInt(generation);
		snapshot.SerializeInt(revision);
		snapshot.SerializeInt(chunkIndex);
		snapshot.SerializeInt(chunkCount);

		int recordCount = 0;
		if (instance.m_aRecords)
			recordCount = instance.m_aRecords.Count();
		snapshot.SerializeInt(recordCount);

		for (int i = 0; i < recordCount; ++i)
		{
			PS_StaticMarkerSnapshotRecord rec = instance.m_aRecords[i];
			int posX = rec.m_iPosWorldX;
			int posY = rec.m_iPosWorldY;
			int markerID = rec.m_iMarkerID;
			int markerOwnerID = rec.m_iMarkerOwnerID;
			int flags = rec.m_iFlags;
			int configID = rec.m_iConfigID;
			int factionFlags = rec.m_iFactionFlags;
			int rotation = rec.m_iRotation;
			int markerType = rec.m_eMarkerType;
			int colorEntry = rec.m_iColorEntry;
			int iconEntry = rec.m_iIconEntry;
			string customText = rec.m_sCustomText;
			bool isTimestampVisible = rec.m_bIsTimestampVisible;
			WorldTimestamp timestamp = rec.m_Timestamp;
			bool isDisabled = rec.m_bIsDisabled;

			snapshot.SerializeInt(posX);
			snapshot.SerializeInt(posY);
			snapshot.SerializeInt(markerID);
			snapshot.SerializeInt(markerOwnerID);
			snapshot.SerializeInt(flags);
			snapshot.SerializeInt(configID);
			snapshot.SerializeInt(factionFlags);
			snapshot.SerializeBytes(rotation, 2);
			snapshot.SerializeBytes(markerType, 1);
			snapshot.SerializeBytes(colorEntry, 1);
			snapshot.SerializeBytes(iconEntry, 2);
			snapshot.SerializeString(customText);
			snapshot.SerializeBool(isTimestampVisible);
			snapshot.SerializeBytes(timestamp, 8);
			snapshot.SerializeBool(isDisabled);
		}

		return true;
	}

	static bool Inject(SSnapSerializerBase snapshot, ScriptCtx ctx, PS_StaticMarkerSnapshotChunk instance)
	{
		snapshot.SerializeInt(instance.m_iGeneration);
		snapshot.SerializeInt(instance.m_iRevision);
		snapshot.SerializeInt(instance.m_iChunkIndex);
		snapshot.SerializeInt(instance.m_iChunkCount);

		int recordCount;
		snapshot.SerializeInt(recordCount);
		if (!instance.m_aRecords)
			instance.m_aRecords = {};
		instance.m_aRecords.Clear();

		for (int i = 0; i < recordCount; ++i)
		{
			PS_StaticMarkerSnapshotRecord rec = new PS_StaticMarkerSnapshotRecord();
			int rotation = 0;
			int markerType = 0;
			int colorEntry = 0;
			int iconEntry = 0;
			string customText;
			bool isTimestampVisible;
			WorldTimestamp timestamp;
			bool isDisabled;

			snapshot.SerializeInt(rec.m_iPosWorldX);
			snapshot.SerializeInt(rec.m_iPosWorldY);
			snapshot.SerializeInt(rec.m_iMarkerID);
			snapshot.SerializeInt(rec.m_iMarkerOwnerID);
			snapshot.SerializeInt(rec.m_iFlags);
			snapshot.SerializeInt(rec.m_iConfigID);
			snapshot.SerializeInt(rec.m_iFactionFlags);
			snapshot.SerializeBytes(rotation, 2);
			snapshot.SerializeBytes(markerType, 1);
			snapshot.SerializeBytes(colorEntry, 1);
			snapshot.SerializeBytes(iconEntry, 2);
			snapshot.SerializeString(customText);
			snapshot.SerializeBool(isTimestampVisible);
			snapshot.SerializeBytes(timestamp, 8);
			snapshot.SerializeBool(isDisabled);

			rec.m_iRotation = rotation;
			rec.m_eMarkerType = markerType;
			rec.m_iColorEntry = colorEntry;
			rec.m_iIconEntry = iconEntry;
			rec.m_sCustomText = customText;
			rec.m_bIsTimestampVisible = isTimestampVisible;
			rec.m_Timestamp = timestamp;
			rec.m_bIsDisabled = isDisabled;

			instance.m_aRecords.Insert(rec);
		}

		return true;
	}

	static void Encode(SSnapSerializerBase snapshot, ScriptCtx ctx, ScriptBitSerializer packet)
	{
		snapshot.EncodeInt(packet); // m_iGeneration
		snapshot.EncodeInt(packet); // m_iRevision
		snapshot.EncodeInt(packet); // m_iChunkIndex
		snapshot.EncodeInt(packet); // m_iChunkCount

		int recordCount;
		snapshot.SerializeBytes(recordCount, 4);
		packet.Serialize(recordCount, 32);

		for (int i = 0; i < recordCount; ++i)
		{
			snapshot.EncodeInt(packet); // m_iPosWorldX
			snapshot.EncodeInt(packet); // m_iPosWorldY
			snapshot.EncodeInt(packet); // m_iMarkerID
			snapshot.EncodeInt(packet); // m_iMarkerOwnerID
			snapshot.EncodeInt(packet); // m_iFlags
			snapshot.EncodeInt(packet); // m_iConfigID
			snapshot.EncodeInt(packet); // m_iFactionFlags
			snapshot.Serialize(packet, 2); // m_iRotation
			snapshot.Serialize(packet, 1); // m_eMarkerType
			snapshot.Serialize(packet, 1); // m_iColorEntry
			snapshot.Serialize(packet, 2); // m_iIconEntry
			snapshot.EncodeString(packet); // m_sCustomText
			snapshot.EncodeBool(packet); // m_bIsTimestampVisible
			snapshot.Serialize(packet, 8); // m_Timestamp
			snapshot.EncodeBool(packet); // m_bIsDisabled
		}
	}

	static bool Decode(ScriptBitSerializer packet, ScriptCtx ctx, SSnapSerializerBase snapshot)
	{
		snapshot.DecodeInt(packet); // m_iGeneration
		snapshot.DecodeInt(packet); // m_iRevision
		snapshot.DecodeInt(packet); // m_iChunkIndex
		snapshot.DecodeInt(packet); // m_iChunkCount

		int recordCount;
		packet.Serialize(recordCount, 32);
		snapshot.SerializeBytes(recordCount, 4);

		for (int i = 0; i < recordCount; ++i)
		{
			snapshot.DecodeInt(packet); // m_iPosWorldX
			snapshot.DecodeInt(packet); // m_iPosWorldY
			snapshot.DecodeInt(packet); // m_iMarkerID
			snapshot.DecodeInt(packet); // m_iMarkerOwnerID
			snapshot.DecodeInt(packet); // m_iFlags
			snapshot.DecodeInt(packet); // m_iConfigID
			snapshot.DecodeInt(packet); // m_iFactionFlags
			snapshot.Serialize(packet, 2); // m_iRotation
			snapshot.Serialize(packet, 1); // m_eMarkerType
			snapshot.Serialize(packet, 1); // m_iColorEntry
			snapshot.Serialize(packet, 2); // m_iIconEntry
			snapshot.DecodeString(packet); // m_sCustomText
			snapshot.DecodeBool(packet); // m_bIsTimestampVisible
			snapshot.Serialize(packet, 8); // m_Timestamp
			snapshot.DecodeBool(packet); // m_bIsDisabled
		}

		return true;
	}

	static bool SnapCompare(SSnapSerializerBase lhs, SSnapSerializerBase rhs, ScriptCtx ctx)
	{
		Print("Cannot use PS_StaticMarkerSnapshotChunk as a replicated property", LogLevel.ERROR);
		return true;
	}

	static bool PropCompare(PS_StaticMarkerSnapshotChunk instance, SSnapSerializerBase snapshot, ScriptCtx ctx)
	{
		Print("Cannot use PS_StaticMarkerSnapshotChunk as a replicated property", LogLevel.ERROR);
		return true;
	}
}
