class PS_PendingMarkerDelta
{
	int m_iGeneration;
	int m_iRevision;
	bool m_bIsRemove;
	ref SCR_MapMarkerBase m_Marker;
	int m_iMarkerID = -1;
}

//! @brief Server-authoritative alliance routing for static map markers, public-only JIP RplSave,
//! and versioned chunked snapshots for restricted markers via Owner RPC.
modded class SCR_MapMarkerManagerComponent
{
	// Server-only state
	protected int m_iPSMarkerRevision = 1;
	protected ref map<int, int> m_mPSPlayerGenerations_S = new map<int, int>();
	protected int m_iPSCapturedRemoveMarkerID = -1;
	protected int m_iPSCapturedRemoveFactionFlags = 0;
	protected bool m_bPSHasCapturedRemove = false;
	protected ref map<int, int> m_mPSDeferredSnapshotGen_S = new map<int, int>();
	protected bool m_bPSConfigRetryScheduled_S;
	protected int m_iPSConfigRetryTries_S;

	protected static const int PS_DEFERRED_SNAPSHOT_DELAY_MS = 250;
	protected static const int PS_DEFERRED_SNAPSHOT_MAX_TRIES = 8;

	// Client-only state
	protected bool m_bPSControllerRegistered_C;
	protected bool m_bPSRplLoaded_C;
	protected bool m_bPSSnapshotRequested_C;
	protected bool m_bPSAllianceReadySubscribed_C;
	protected int m_iPSActiveGeneration_C = 0;
	protected int m_iPSAppliedGeneration_C = 0;
	protected int m_iPSAppliedRevision_C = 0;
	protected int m_iPSPendingSnapshotGen_C = 0;
	protected int m_iPSPendingSnapshotRev_C = 0;
	protected int m_iPSPendingChunkCount_C = 0;
	protected ref map<int, ref PS_StaticMarkerSnapshotChunk> m_mPSPendingChunks_C = new map<int, ref PS_StaticMarkerSnapshotChunk>();
	protected ref array<ref PS_PendingMarkerDelta> m_aPSPendingDeltas_C = {};

	override void OnDelete(IEntity owner)
	{
		if (GetGame() && GetGame().GetCallqueue())
		{
			GetGame().GetCallqueue().Remove(PS_CheckDelayedSnapshotRequest_C);
			GetGame().GetCallqueue().Remove(PS_SendDeferredSnapshots_S);
		}

		if (m_bPSAllianceReadySubscribed_C)
		{
			PS_AllianceManagerComponent.GetOnAlliancesReady().Remove(PS_OnAlliancesReady_C);
			m_bPSAllianceReadySubscribed_C = false;
		}

		m_mPSPendingChunks_C.Clear();
		m_aPSPendingDeltas_C.Clear();
		m_mPSPlayerGenerations_S.Clear();
		m_mPSDeferredSnapshotGen_S.Clear();
		m_bPSConfigRetryScheduled_S = false;
		m_iPSConfigRetryTries_S = 0;

		super.OnDelete(owner);
	}

	override void OnPlayerDisconnected(int playerId, KickCauseCode cause, int timeout)
	{
		super.OnPlayerDisconnected(playerId, cause, timeout);
		if (Replication.IsServer())
		{
			m_mPSPlayerGenerations_S.Remove(playerId);
			m_mPSDeferredSnapshotGen_S.Remove(playerId);
		}
	}

	bool PS_AreFactionFlagsVisibleToFaction(int factionFlags, FactionKey recipientFactionKey)
	{
		if (factionFlags == 0)
			return true;

		if (recipientFactionKey == "")
			return false;

		FactionManager fm = GetGame().GetFactionManager();
		if (!fm || !fm.GetFactionByKey(recipientFactionKey))
			return false;

		array<Faction> factions = {};
		fm.GetFactionsList(factions);
		foreach (Faction sourceFaction : factions)
		{
			if (!sourceFaction)
				continue;

			int idx = fm.GetFactionIndex(sourceFaction);
			if (idx < 0)
				continue;

			int bit = Math.Pow(2, idx);
			if ((factionFlags & bit) == 0)
				continue;

			if (PS_AllianceManagerComponent.CanShareMarkersBetween(sourceFaction.GetFactionKey(), recipientFactionKey))
				return true;
		}

		return false;
	}

	bool PS_IsMarkerVisibleToFaction(notnull SCR_MapMarkerBase marker, FactionKey recipientFactionKey)
	{
		return PS_AreFactionFlagsVisibleToFaction(marker.GetMarkerFactionFlags(), recipientFactionKey);
	}

	protected int PS_GetOrInitPlayerGeneration_S(int playerId)
	{
		int gen;
		if (!m_mPSPlayerGenerations_S.Find(playerId, gen) || gen <= 0)
		{
			gen = 1;
			m_mPSPlayerGenerations_S.Set(playerId, gen);
		}
		return gen;
	}

	protected int PS_IncrementPlayerGeneration_S(int playerId)
	{
		int gen = PS_GetOrInitPlayerGeneration_S(playerId) + 1;
		m_mPSPlayerGenerations_S.Set(playerId, gen);
		return gen;
	}

	protected PS_PlayableControllerComponent PS_GetPlayerBridge_S(int playerId)
	{
		PlayerManager pm = GetGame().GetPlayerManager();
		if (!pm)
			return null;

		PlayerController controller = pm.GetPlayerController(playerId);
		if (!controller)
			return null;

		return PS_PlayableControllerComponent.Cast(controller.FindComponent(PS_PlayableControllerComponent));
	}

	//! Server only. Sends an authoritative chunked snapshot for the player's current faction.
	void PS_SendRestrictedSnapshotToPlayer_S(int playerId)
	{
		if (!Replication.IsServer() || playerId <= 0)
			return;

		int gen = PS_GetOrInitPlayerGeneration_S(playerId);
		Faction faction = SCR_FactionManager.SGetPlayerFaction(playerId);
		PS_SendRestrictedSnapshotForGen_S(playerId, gen, faction);
	}

	protected void PS_SendRestrictedSnapshotForGen_S(int playerId, int generation, Faction playerFaction)
	{
		// An empty snapshot wipes every restricted marker on the client, so it must never be sent
		// while the alliance configuration is still unvalidated; retry until it resolves.
		if (!PS_AllianceManagerComponent.IsConfigAvailable())
		{
			PS_DeferSnapshotRequest_S(playerId, generation);
			return;
		}

		PS_PlayableControllerComponent bridge = PS_GetPlayerBridge_S(playerId);
		if (!bridge)
			return;

		int snapshotRevision = m_iPSMarkerRevision;
		array<ref PS_StaticMarkerSnapshotRecord> records = {};
		set<int> seenIds = new set<int>();

		FactionKey recipientKey = "";
		if (playerFaction)
			recipientKey = playerFaction.GetFactionKey();

		if (recipientKey != "")
		{
			PS_CollectRestrictedRecords(m_aStaticMarkers, false, recipientKey, records, seenIds);
			PS_CollectRestrictedRecords(m_aDisabledMarkers, true, recipientKey, records, seenIds);
		}

		int totalCount = records.Count();
		if (totalCount == 0)
		{
			PS_StaticMarkerSnapshotChunk emptyChunk = new PS_StaticMarkerSnapshotChunk();
			emptyChunk.m_iGeneration = generation;
			emptyChunk.m_iRevision = snapshotRevision;
			emptyChunk.m_iChunkIndex = 0;
			emptyChunk.m_iChunkCount = 1;
			bridge.PS_SendRestrictedMarkerChunk_S(emptyChunk);
			return;
		}

		int maxPerChunk = PS_StaticMarkerSnapshotChunk.MAX_RECORDS_PER_CHUNK;
		int chunkCount = (totalCount + maxPerChunk - 1) / maxPerChunk;
		for (int c = 0; c < chunkCount; c++)
		{
			PS_StaticMarkerSnapshotChunk chunk = new PS_StaticMarkerSnapshotChunk();
			chunk.m_iGeneration = generation;
			chunk.m_iRevision = snapshotRevision;
			chunk.m_iChunkIndex = c;
			chunk.m_iChunkCount = chunkCount;

			int startIdx = c * maxPerChunk;
			int endIdx = Math.Min(startIdx + maxPerChunk, totalCount);
			for (int i = startIdx; i < endIdx; i++)
				chunk.m_aRecords.Insert(records[i]);

			bridge.PS_SendRestrictedMarkerChunk_S(chunk);
		}
	}

	//! Server only. Queues one snapshot for the player while the alliance configuration is
	//! unvalidated and arms a single shared retry tick.
	protected void PS_DeferSnapshotRequest_S(int playerId, int generation)
	{
		m_mPSDeferredSnapshotGen_S.Set(playerId, generation);
		PS_ScheduleDeferredSnapshotTick_S();
	}

	protected void PS_ScheduleDeferredSnapshotTick_S()
	{
		if (m_bPSConfigRetryScheduled_S)
			return;

		if (!GetGame() || !GetGame().GetCallqueue())
			return;

		m_bPSConfigRetryScheduled_S = true;
		GetGame().GetCallqueue().CallLater(PS_SendDeferredSnapshots_S, PS_DEFERRED_SNAPSHOT_DELAY_MS, false);
	}

	//! Server only. Replays the queued snapshots once the alliance configuration resolves.
	//! A queued generation that was already superseded by a later faction change is dropped.
	protected void PS_SendDeferredSnapshots_S()
	{
		m_bPSConfigRetryScheduled_S = false;

		if (!Replication.IsServer() || m_mPSDeferredSnapshotGen_S.Count() == 0)
			return;

		if (!PS_AllianceManagerComponent.IsConfigAvailable())
		{
			if (m_iPSConfigRetryTries_S >= PS_DEFERRED_SNAPSHOT_MAX_TRIES)
			{
				Print(string.Format("[PS_Markers] Alliance config unavailable after %1 retries; dropping %2 deferred snapshot request(s).",
					m_iPSConfigRetryTries_S, m_mPSDeferredSnapshotGen_S.Count()), LogLevel.WARNING);
				m_mPSDeferredSnapshotGen_S.Clear();
				m_iPSConfigRetryTries_S = 0;
				return;
			}

			m_iPSConfigRetryTries_S++;
			PS_ScheduleDeferredSnapshotTick_S();
			return;
		}

		m_iPSConfigRetryTries_S = 0;

		PlayerManager playerManager = GetGame().GetPlayerManager();
		if (!playerManager)
			return;

		array<int> playerIds = {};
		playerManager.GetPlayers(playerIds);

		foreach (int playerId : playerIds)
		{
			int generation;
			if (!m_mPSDeferredSnapshotGen_S.Find(playerId, generation))
				continue;

			m_mPSDeferredSnapshotGen_S.Remove(playerId);

			if (generation != PS_GetOrInitPlayerGeneration_S(playerId))
				continue;

			PS_SendRestrictedSnapshotForGen_S(playerId, generation, SCR_FactionManager.SGetPlayerFaction(playerId));
		}
	}

	protected void PS_CollectRestrictedRecords(array<ref SCR_MapMarkerBase> source, bool isDisabled, FactionKey recipientKey, notnull array<ref PS_StaticMarkerSnapshotRecord> outRecords, notnull set<int> seenIds)
	{
		if (!source)
			return;

		foreach (SCR_MapMarkerBase marker : source)
		{
			if (!marker)
				continue;

			int markerID = marker.GetMarkerID();
			if (markerID == -1 || marker.GetMarkerFactionFlags() == 0)
				continue;

			if (seenIds.Contains(markerID))
				continue;

			if (!PS_IsMarkerVisibleToFaction(marker, recipientKey))
				continue;

			seenIds.Insert(markerID);
			outRecords.Insert(PS_StaticMarkerSnapshotRecord.FromMarker(marker, isDisabled));
		}
	}

	//! Server only. Routes restricted marker additions to entitled faction and allied players.
	override void OnAskAddStaticMarker(SCR_MapMarkerBase markerData)
	{
		if (!Replication.IsServer())
		{
			super.OnAskAddStaticMarker(markerData);
			return;
		}

		if (!markerData)
			return;

		if (markerData.GetMarkerFactionFlags() == 0)
		{
			super.OnAskAddStaticMarker(markerData);
			return;
		}

		int rev = ++m_iPSMarkerRevision;

		FactionManager factionManager = GetGame().GetFactionManager();
		PlayerManager playerManager = GetGame().GetPlayerManager();
		if (!factionManager || !playerManager || !PS_AllianceManagerComponent.IsConfigAvailable())
			return;

		array<int> playerIds = {};
		playerManager.GetPlayers(playerIds);

		foreach (int playerId : playerIds)
		{
			Faction faction = SCR_FactionManager.SGetPlayerFaction(playerId);
			if (!faction)
				continue;

			if (!PS_IsMarkerVisibleToFaction(markerData, faction.GetFactionKey()))
				continue;

			PS_PlayableControllerComponent bridge = PS_GetPlayerBridge_S(playerId);
			if (!bridge)
				continue;

			int gen = PS_GetOrInitPlayerGeneration_S(playerId);
			bridge.PS_SendRestrictedAddMarker_S(markerData, gen, rev);
		}
	}

	//! Server only. Captures faction flags before SCR_MapMarkerSyncComponent deletes the server entry.
	void PS_CapturePendingRemoveAccess_S(int markerID)
	{
		if (!Replication.IsServer() || markerID == -1)
			return;

		SCR_MapMarkerBase marker = GetStaticMarkerByID(markerID);
		if (!marker)
			marker = GetDisabledMarkerByID(markerID);

		if (!marker)
			return;

		m_iPSCapturedRemoveMarkerID = markerID;
		m_iPSCapturedRemoveFactionFlags = marker.GetMarkerFactionFlags();
		m_bPSHasCapturedRemove = true;
	}

	void PS_ClearPendingRemoveAccess_S(int markerID)
	{
		if (!m_bPSHasCapturedRemove || m_iPSCapturedRemoveMarkerID != markerID)
			return;

		m_iPSCapturedRemoveMarkerID = -1;
		m_iPSCapturedRemoveFactionFlags = 0;
		m_bPSHasCapturedRemove = false;
	}

	override void OnRemoveSynchedMarker(int markerID)
	{
		if (Replication.IsServer() && (!m_bPSHasCapturedRemove || m_iPSCapturedRemoveMarkerID != markerID))
			PS_CapturePendingRemoveAccess_S(markerID);

		super.OnRemoveSynchedMarker(markerID);
	}

	//! Server only. Public removals keep vanilla broadcast; restricted removals target entitled recipients.
	override void OnAskRemoveStaticMarker(int markerID)
	{
		if (!Replication.IsServer())
		{
			super.OnAskRemoveStaticMarker(markerID);
			return;
		}

		bool hasCapture = m_bPSHasCapturedRemove && m_iPSCapturedRemoveMarkerID == markerID;
		int capturedFlags = m_iPSCapturedRemoveFactionFlags;
		PS_ClearPendingRemoveAccess_S(markerID);

		if (!hasCapture)
			return;

		if (capturedFlags == 0)
		{
			super.OnAskRemoveStaticMarker(markerID);
			return;
		}

		int rev = ++m_iPSMarkerRevision;

		FactionManager factionManager = GetGame().GetFactionManager();
		PlayerManager playerManager = GetGame().GetPlayerManager();
		if (!factionManager || !playerManager || !PS_AllianceManagerComponent.IsConfigAvailable())
			return;

		array<int> playerIds = {};
		playerManager.GetPlayers(playerIds);

		foreach (int playerId : playerIds)
		{
			Faction faction = SCR_FactionManager.SGetPlayerFaction(playerId);
			if (!faction)
				continue;

			if (!PS_AreFactionFlagsVisibleToFaction(capturedFlags, faction.GetFactionKey()))
				continue;

			PS_PlayableControllerComponent bridge = PS_GetPlayerBridge_S(playerId);
			if (!bridge)
				continue;

			int gen = PS_GetOrInitPlayerGeneration_S(playerId);
			bridge.PS_SendRestrictedRemoveMarker_S(markerID, gen, rev);
		}
	}

	override void OnPlayerFactionChanged_S(int playerID, SCR_PlayerFactionAffiliationComponent playerComponent, Faction faction)
	{
		super.OnPlayerFactionChanged_S(playerID, playerComponent, faction);

		if (!Replication.IsServer() || playerID <= 0)
			return;

		int gen = PS_IncrementPlayerGeneration_S(playerID);
		PS_SendRestrictedSnapshotForGen_S(playerID, gen, faction);
	}

	//! Client: inserts restricted markers without vanilla's foreign-faction deletion, preserving
	//! dedup across active/disabled arrays, profanity filtering, and map widget creation.
	protected void PS_InsertClientRestrictedMarker_C(notnull SCR_MapMarkerBase marker, bool isDisabled)
	{
		int markerID = marker.GetMarkerID();
		if (markerID != -1 && (GetStaticMarkerByID(markerID) || GetDisabledMarkerByID(markerID)))
			return;

		if (isDisabled)
			m_aDisabledMarkers.Insert(marker);
		else
			m_aStaticMarkers.Insert(marker);

		if (marker.GetMarkerOwnerID() > -1)
			marker.RequestProfanityFilter();

		if (!isDisabled)
		{
			SCR_MapEntity mapEnt = SCR_MapEntity.GetMapInstance();
			if (mapEnt && mapEnt.IsOpen() && mapEnt.GetMapUIComponent(SCR_MapMarkersUI))
				marker.OnCreateMarker(true);
		}

		CheckMarkersUserRestrictions();
	}

	override void OnAddSynchedMarker(SCR_MapMarkerBase marker)
	{
		if (Replication.IsServer())
		{
			super.OnAddSynchedMarker(marker);
			return;
		}

		if (!marker)
			return;

		int markerID = marker.GetMarkerID();
		if (markerID != -1 && (GetStaticMarkerByID(markerID) || GetDisabledMarkerByID(markerID)))
			return;

		if (marker.GetMarkerFactionFlags() == 0)
		{
			super.OnAddSynchedMarker(marker);
			return;
		}

		Faction localFaction = SCR_FactionManager.SGetLocalPlayerFaction();
		if (!localFaction || !PS_IsMarkerVisibleToFaction(marker, localFaction.GetFactionKey()))
			return;

		PS_InsertClientRestrictedMarker_C(marker, false);
	}

	protected void PS_CollectPublicMarkers(array<ref SCR_MapMarkerBase> source, notnull array<SCR_MapMarkerBase> outMarkers, notnull set<int> seenIds)
	{
		if (!source)
			return;

		foreach (SCR_MapMarkerBase marker : source)
		{
			if (!marker)
				continue;

			int markerID = marker.GetMarkerID();
			if (markerID == -1 || marker.GetMarkerFactionFlags() != 0)
				continue;

			if (seenIds.Contains(markerID))
				continue;

			seenIds.Insert(markerID);
			outMarkers.Insert(marker);
		}
	}

	//! Public-only JIP snapshot: never mutates server arrays and never leaks restricted markers.
	override event protected bool RplSave(ScriptBitWriter writer)
	{
		array<SCR_MapMarkerBase> publicMarkers = {};
		set<int> seenIds = new set<int>();
		PS_CollectPublicMarkers(m_aStaticMarkers, publicMarkers, seenIds);
		PS_CollectPublicMarkers(m_aDisabledMarkers, publicMarkers, seenIds);

		int count = publicMarkers.Count();
		writer.WriteInt(count);
		if (count == 0)
			return true;

		WorldTimestamp timestamp;
		foreach (SCR_MapMarkerBase marker : publicMarkers)
		{
			int pos[2];
			marker.GetWorldPos(pos);

			writer.WriteInt(pos[0]);
			writer.WriteInt(pos[1]);
			writer.WriteInt(marker.GetMarkerID());
			writer.WriteInt(marker.GetMarkerOwnerID());
			writer.WriteInt(marker.GetFlags());
			writer.WriteInt(marker.GetMarkerConfigID());
			writer.WriteInt(marker.GetMarkerFactionFlags());
			writer.Write(marker.GetRotation(), 16);
			writer.Write(marker.GetType(), 8);
			writer.Write(marker.GetColorEntry(), 8);
			writer.Write(marker.GetIconEntry(), 16);
			writer.WriteString(marker.GetCustomText());
			writer.WriteBool(marker.IsTimestampVisible());
			if (marker.IsTimestampVisible())
			{
				timestamp = marker.GetTimestamp();
				writer.Write(timestamp, 64);
			}
		}

		return true;
	}

	override event protected bool RplLoad(ScriptBitReader reader)
	{
		bool loaded = super.RplLoad(reader);

		if (!Replication.IsServer())
		{
			PS_DeduplicateStaticMarkers();
			PS_DropRestrictedMarkers(m_aStaticMarkers, "", false);
			PS_DropRestrictedMarkers(m_aDisabledMarkers, "", false);

			m_bPSRplLoaded_C = true;
			PS_TryApplyAssembledSnapshot_C();
			PS_TryRequestRestrictedSnapshot_C();
		}

		return loaded;
	}

	protected void PS_DeduplicateStaticMarkers()
	{
		set<int> seenIds = new set<int>();
		PS_DeduplicateArray(m_aStaticMarkers, seenIds);
		PS_DeduplicateArray(m_aDisabledMarkers, seenIds);
	}

	protected void PS_DeduplicateArray(array<ref SCR_MapMarkerBase> markers, notnull set<int> seenIds)
	{
		if (!markers)
			return;

		for (int i = markers.Count() - 1; i >= 0; i--)
		{
			SCR_MapMarkerBase marker = markers[i];
			if (!marker)
			{
				markers.Remove(i);
				continue;
			}

			int markerID = marker.GetMarkerID();
			if (markerID == -1)
				continue;

			if (seenIds.Contains(markerID))
			{
				markers.Remove(i);
				marker.OnDelete();
			}
			else
			{
				seenIds.Insert(markerID);
			}
		}
	}

	override void RegisterLocalController(notnull PlayerController playerController)
	{
		super.RegisterLocalController(playerController);
		m_bPSControllerRegistered_C = true;
		PS_TryRequestRestrictedSnapshot_C();
	}

	protected void PS_TryRequestRestrictedSnapshot_C()
	{
		if (Replication.IsServer() || m_bPSSnapshotRequested_C)
			return;

		if (!m_bPSControllerRegistered_C || !m_bPSRplLoaded_C)
			return;

		PS_AllianceManagerComponent allianceMgr = PS_AllianceManagerComponent.GetInstance();
		if (allianceMgr)
		{
			if (!allianceMgr.IsReady())
			{
				PS_EnsureAllianceReadySubscription_C();
				return;
			}

			PS_SendSnapshotRequestNow_C();
			return;
		}

		// Manager may be absent or still initializing in this frame; recheck next frame.
		PS_EnsureAllianceReadySubscription_C();
		if (GetGame() && GetGame().GetCallqueue())
			GetGame().GetCallqueue().CallLater(PS_CheckDelayedSnapshotRequest_C, 0, false);
	}

	protected void PS_EnsureAllianceReadySubscription_C()
	{
		if (m_bPSAllianceReadySubscribed_C)
			return;

		m_bPSAllianceReadySubscribed_C = true;
		PS_AllianceManagerComponent.GetOnAlliancesReady().Insert(PS_OnAlliancesReady_C);
	}

	protected void PS_OnAlliancesReady_C(PS_AllianceManagerComponent manager)
	{
		if (m_bPSAllianceReadySubscribed_C)
		{
			PS_AllianceManagerComponent.GetOnAlliancesReady().Remove(PS_OnAlliancesReady_C);
			m_bPSAllianceReadySubscribed_C = false;
		}

		PS_TryRequestRestrictedSnapshot_C();
	}

	protected void PS_CheckDelayedSnapshotRequest_C()
	{
		if (Replication.IsServer() || m_bPSSnapshotRequested_C)
			return;

		PS_AllianceManagerComponent allianceMgr = PS_AllianceManagerComponent.GetInstance();
		if (allianceMgr && !allianceMgr.IsReady())
		{
			PS_EnsureAllianceReadySubscription_C();
			return;
		}

		PS_SendSnapshotRequestNow_C();
	}

	protected void PS_SendSnapshotRequestNow_C()
	{
		if (m_bPSSnapshotRequested_C)
			return;

		PlayerController pc = GetGame().GetPlayerController();
		if (!pc)
			return;

		PS_PlayableControllerComponent bridge = PS_PlayableControllerComponent.Cast(pc.FindComponent(PS_PlayableControllerComponent));
		if (!bridge)
			return;

		m_bPSSnapshotRequested_C = true;
		bridge.PS_RequestRestrictedMarkerSnapshot_C();
	}

	protected void PS_AdvanceClientGeneration_C(int newGeneration)
	{
		m_iPSActiveGeneration_C = newGeneration;
		m_iPSPendingSnapshotGen_C = 0;
		m_iPSPendingSnapshotRev_C = 0;
		m_iPSPendingChunkCount_C = 0;
		m_mPSPendingChunks_C.Clear();

		for (int i = m_aPSPendingDeltas_C.Count() - 1; i >= 0; i--)
		{
			if (!m_aPSPendingDeltas_C[i] || m_aPSPendingDeltas_C[i].m_iGeneration < newGeneration)
				m_aPSPendingDeltas_C.Remove(i);
		}

		PS_DropRestrictedMarkers(m_aStaticMarkers, "", true);
		PS_DropRestrictedMarkers(m_aDisabledMarkers, "", true);
	}

	//! Client: receives one snapshot chunk and applies once all chunks for that generation/revision arrive.
	void PS_OnReceiveRestrictedChunk_C(PS_StaticMarkerSnapshotChunk chunk)
	{
		if (Replication.IsServer() || !chunk)
			return;

		if (chunk.m_iGeneration <= 0 || chunk.m_iChunkCount <= 0 || chunk.m_iChunkIndex < 0 || chunk.m_iChunkIndex >= chunk.m_iChunkCount)
			return;

		if (chunk.m_iGeneration < m_iPSActiveGeneration_C)
			return;

		if (chunk.m_iGeneration > m_iPSActiveGeneration_C)
			PS_AdvanceClientGeneration_C(chunk.m_iGeneration);

		if (m_iPSAppliedGeneration_C == chunk.m_iGeneration && chunk.m_iRevision <= m_iPSAppliedRevision_C)
			return;

		if (m_iPSPendingSnapshotGen_C != chunk.m_iGeneration || chunk.m_iRevision > m_iPSPendingSnapshotRev_C)
		{
			m_mPSPendingChunks_C.Clear();
			m_iPSPendingSnapshotGen_C = chunk.m_iGeneration;
			m_iPSPendingSnapshotRev_C = chunk.m_iRevision;
			m_iPSPendingChunkCount_C = chunk.m_iChunkCount;
		}
		else if (chunk.m_iRevision < m_iPSPendingSnapshotRev_C || m_iPSPendingChunkCount_C != chunk.m_iChunkCount)
		{
			return;
		}

		if (m_mPSPendingChunks_C.Contains(chunk.m_iChunkIndex))
			return;

		m_mPSPendingChunks_C.Set(chunk.m_iChunkIndex, chunk);
		PS_TryApplyAssembledSnapshot_C();
	}

	protected void PS_TryApplyAssembledSnapshot_C()
	{
		if (!m_bPSRplLoaded_C || m_iPSPendingChunkCount_C <= 0)
			return;

		if (m_iPSPendingSnapshotGen_C != m_iPSActiveGeneration_C)
			return;

		if (m_mPSPendingChunks_C.Count() != m_iPSPendingChunkCount_C)
			return;

		PS_DropRestrictedMarkers(m_aStaticMarkers, "", true);
		PS_DropRestrictedMarkers(m_aDisabledMarkers, "", true);

		for (int c = 0; c < m_iPSPendingChunkCount_C; c++)
		{
			PS_StaticMarkerSnapshotChunk chunk;
			if (!m_mPSPendingChunks_C.Find(c, chunk) || !chunk || !chunk.m_aRecords)
				continue;

			foreach (PS_StaticMarkerSnapshotRecord rec : chunk.m_aRecords)
			{
				if (!rec)
					continue;

				SCR_MapMarkerBase marker = rec.ToMarker();
				if (marker)
					PS_InsertClientRestrictedMarker_C(marker, rec.m_bIsDisabled);
			}
		}

		m_iPSAppliedGeneration_C = m_iPSPendingSnapshotGen_C;
		m_iPSAppliedRevision_C = m_iPSPendingSnapshotRev_C;
		m_iPSPendingSnapshotGen_C = 0;
		m_iPSPendingSnapshotRev_C = 0;
		m_iPSPendingChunkCount_C = 0;
		m_mPSPendingChunks_C.Clear();

		PS_ApplyPendingDeltas_C();
	}

	protected void PS_ApplyPendingDeltas_C()
	{
		if (m_aPSPendingDeltas_C.IsEmpty())
			return;

		// Sort ascending by Revision (insertion sort, deltas count is small)
		int count = m_aPSPendingDeltas_C.Count();
		for (int i = 1; i < count; i++)
		{
			PS_PendingMarkerDelta cur = m_aPSPendingDeltas_C[i];
			int j = i - 1;
			while (j >= 0 && m_aPSPendingDeltas_C[j].m_iRevision > cur.m_iRevision)
			{
				m_aPSPendingDeltas_C[j + 1] = m_aPSPendingDeltas_C[j];
				j--;
			}
			m_aPSPendingDeltas_C[j + 1] = cur;
		}

		foreach (PS_PendingMarkerDelta delta : m_aPSPendingDeltas_C)
		{
			if (!delta || delta.m_iGeneration != m_iPSAppliedGeneration_C)
				continue;

			if (delta.m_iRevision <= m_iPSAppliedRevision_C)
				continue;

			if (delta.m_bIsRemove)
				OnRemoveSynchedMarker(delta.m_iMarkerID);
			else if (delta.m_Marker)
				PS_InsertClientRestrictedMarker_C(delta.m_Marker, false);

			m_iPSAppliedRevision_C = delta.m_iRevision;
		}

		m_aPSPendingDeltas_C.Clear();
	}

	void PS_OnReceiveRestrictedAdd_C(SCR_MapMarkerBase marker, int generation, int revision)
	{
		if (Replication.IsServer() || !marker || generation <= 0)
			return;

		if (generation < m_iPSActiveGeneration_C)
			return;

		if (generation > m_iPSActiveGeneration_C)
			PS_AdvanceClientGeneration_C(generation);

		if (m_iPSAppliedGeneration_C == generation && m_bPSRplLoaded_C)
		{
			if (revision <= m_iPSAppliedRevision_C)
				return;

			PS_InsertClientRestrictedMarker_C(marker, false);
			m_iPSAppliedRevision_C = revision;
			return;
		}

		PS_QueuePendingDelta_C(generation, revision, false, marker, marker.GetMarkerID());
	}

	void PS_OnReceiveRestrictedRemove_C(int markerID, int generation, int revision)
	{
		if (Replication.IsServer() || generation <= 0)
			return;

		if (generation < m_iPSActiveGeneration_C)
			return;

		if (generation > m_iPSActiveGeneration_C)
			PS_AdvanceClientGeneration_C(generation);

		if (m_iPSAppliedGeneration_C == generation && m_bPSRplLoaded_C)
		{
			if (revision <= m_iPSAppliedRevision_C)
				return;

			OnRemoveSynchedMarker(markerID);
			m_iPSAppliedRevision_C = revision;
			return;
		}

		PS_QueuePendingDelta_C(generation, revision, true, null, markerID);
	}

	protected void PS_QueuePendingDelta_C(int generation, int revision, bool isRemove, SCR_MapMarkerBase marker, int markerID)
	{
		foreach (PS_PendingMarkerDelta existing : m_aPSPendingDeltas_C)
		{
			if (existing && existing.m_iGeneration == generation && existing.m_iRevision == revision)
				return;
		}

		PS_PendingMarkerDelta delta = new PS_PendingMarkerDelta();
		delta.m_iGeneration = generation;
		delta.m_iRevision = revision;
		delta.m_bIsRemove = isRemove;
		delta.m_Marker = marker;
		delta.m_iMarkerID = markerID;
		m_aPSPendingDeltas_C.Insert(delta);
	}

	//! Drops restricted synced markers unentitled to targetFactionKey (or all restricted synced markers
	//! when dropAllRestricted is true). Preserves public markers (factionFlags = 0) and local markers (ID = -1).
	protected void PS_DropRestrictedMarkers(array<ref SCR_MapMarkerBase> markers, FactionKey targetFactionKey, bool dropAllRestricted)
	{
		if (!markers)
			return;

		for (int i = markers.Count() - 1; i >= 0; i--)
		{
			SCR_MapMarkerBase marker = markers[i];
			if (!marker || marker.GetMarkerID() == -1 || marker.GetMarkerFactionFlags() == 0)
				continue;

			if (!dropAllRestricted && targetFactionKey != "" && PS_IsMarkerVisibleToFaction(marker, targetFactionKey))
				continue;

			markers.Remove(i);
			marker.OnDelete();
		}
	}

	//! Client: uses alliance visibility predicate instead of vanilla's single-faction deletion.
	override protected void OnPlayerFactionChanged(notnull FactionAffiliationComponent owner, Faction previousFaction, Faction newFaction)
	{
		if (Replication.IsServer())
			return;

		if (!PS_AllianceManagerComponent.IsConfigAvailable())
			return;

		FactionKey newFactionKey = "";
		if (newFaction)
			newFactionKey = newFaction.GetFactionKey();

		PS_DropRestrictedMarkers(m_aStaticMarkers, newFactionKey, false);
		PS_DropRestrictedMarkers(m_aDisabledMarkers, newFactionKey, false);
	}

	override void Update(float timeSlice)
	{
		// Vanilla OnPostInit already resolves m_MapEntity once; re-subscribing to
		// GetOnMapPanEnd() here duplicated the listener on every cache miss.
		if (!m_MapEntity)
			m_MapEntity = SCR_MapEntity.GetMapInstance();

		super.Update(timeSlice);
	}

	override void OnMapPanEnd(float x, float y)
	{
		if (m_MapEntity)
			super.OnMapPanEnd(x, y);
	}

	//! @brief Bumps marker revision and pushes restricted snapshots to connected players after resume.
	void PS_NotifyResumeMarkersChanged_S()
	{
		if (!Replication.IsServer())
			return;

		m_iPSMarkerRevision++;
		PlayerManager pm = GetGame().GetPlayerManager();
		if (!pm)
			return;

		array<int> playerIds = {};
		pm.GetPlayers(playerIds);
		foreach (int playerId : playerIds)
		{
			if (playerId <= 0)
				continue;

			int gen = PS_IncrementPlayerGeneration_S(playerId);
			PS_SendRestrictedSnapshotForGen_S(playerId, gen, SCR_FactionManager.SGetPlayerFaction(playerId));
		}
	}
}
