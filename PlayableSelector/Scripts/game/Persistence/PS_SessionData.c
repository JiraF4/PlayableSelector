//! @brief Serializable squad metadata keyed by map entity name (or persistence id for GM-spawned squads).
class PS_SquadRecord
{
	string name;
	int frequency;
	string customName;

	static string KeyOf(notnull SCR_AIGroup group)
	{
		string entityName = group.GetName();
		if (entityName != "")
			return entityName;

		PersistenceSystem persistence = PersistenceSystem.GetInstance();
		if (!persistence)
			return "";

		UUID id = persistence.GetId(group);
		if (id.IsNull())
			return "";

		return id;
	}

	static bool IsIdKey(string key)
	{
		UUID id = key;
		return !id.IsNull();
	}

	static SCR_AIGroup Find(string key)
	{
		if (key == "")
			return null;

		SCR_AIGroup group = SCR_AIGroup.Cast(GetGame().GetWorld().FindEntityByName(key));
		if (group || !IsIdKey(key))
			return group;

		PersistenceSystem persistence = PersistenceSystem.GetInstance();
		if (!persistence)
			return null;

		UUID id = key;
		return SCR_AIGroup.Cast(persistence.FindById(id));
	}
}

class PS_SlotRecord
{
	string name;
	UUID body;
	string squad;
	string holderKey;
	string holderName;
	FactionKey factionKey;
	bool kia;
	bool locked;
	bool pinned;
	int sortKey;
}

class PS_SessionRecord
{
	int version;
	int state;
	int freezePhase;
	float freezeRemainingMs;
	bool freezeEndDeployed;
	float hardFreezeRemaining;
	bool dayAdvance;
	float elapsedSeconds;
	float gameStartTime;
	float gameStartElapsedTime;
	int missionEndDuration;
	float missionEndStartedAt;

	bool stageTimerActive;
	bool stageTimerPaused;
	float stageTimerRemainingSec;
	float stageElapsedSec;

	string replaySession;
	int replaySegment;

	ref array<ref PS_SquadRecord> squads = {};
	ref array<ref PS_SlotRecord> slots = {};
	ref array<ref PS_KillInfo> killHistory = {};
	ref PS_StatsContinuation stats;
}

class PS_SessionData : PersistentState
{
}

class PS_SessionSerializer : ScriptedStateSerializer
{
	static const int VERSION = 1;

	override static typename GetTargetType()
	{
		return PS_SessionData;
	}

	override ESerializeResult Serialize(notnull Managed instance, notnull SaveContext context)
	{
		PS_GameModeCoop gm = PS_GameModeCoop.GetInstance();
		PS_PlayableManager pm = PS_PlayableManager.GetInstance();
		if (!gm || !pm || gm.GetState() != SCR_EGameModeState.GAME)
			return ESerializeResult.DEFAULT;

		PS_SessionRecord record = new PS_SessionRecord();
		record.version = VERSION;
		record.state = gm.GetState();
		record.elapsedSeconds = gm.GetElapsedTime();
		record.gameStartTime = gm.GetGameStartTime();
		record.gameStartElapsedTime = gm.GetGameStartElapsedTime();
		record.missionEndDuration = gm.GetMissionEndDuration();
		record.missionEndStartedAt = gm.GetMissionEndStartedAt();

		PS_FreezeManager freezeMgr = PS_FreezeManager.GetInstance();
		if (freezeMgr)
		{
			record.freezePhase = freezeMgr.GetFreezePhase();
			record.freezeRemainingMs = freezeMgr.GetCurrentFreezeTime();
			record.freezeEndDeployed = freezeMgr.HasFreezeEndDeployed();
			record.hardFreezeRemaining = freezeMgr.GetSavedHardFreezeRemaining();
			record.dayAdvance = freezeMgr.GetPreHoldDayAdvance();
		}

		PS_StageTimerManager stageTimer = PS_StageTimerManager.GetInstance();
		if (stageTimer)
		{
			record.stageTimerActive = stageTimer.IsTimerActive();
			record.stageTimerPaused = stageTimer.IsPaused();
			record.stageTimerRemainingSec = stageTimer.GetRemainingSeconds();
			record.stageElapsedSec = stageTimer.GetElapsedSeconds();
		}

		typename replayType = "RR_ReplayRecorderComponent".ToType();
		if (replayType)
		{
			GenericComponent replayComp = GenericComponent.Cast(gm.FindComponent(replayType));
			if (replayComp)
			{
				bool isRec = false;
				GetGame().GetScriptModule().Call(replayComp, "IsRecording_S", false, isRec);
				if (isRec)
				{
					string sess = "";
					int seg = 0;
					GetGame().GetScriptModule().Call(replayComp, "GetSession", false, sess);
					GetGame().GetScriptModule().Call(replayComp, "GetSegment", false, seg);
					record.replaySession = sess;
					record.replaySegment = seg;
				}
			}
		}

		PS_KillListManager killList = PS_KillListManager.GetInstance();
		if (killList && killList.GetKillHistory())
		{
			foreach (PS_KillInfo k : killList.GetKillHistory())
			{
				if (k)
					record.killHistory.Insert(k);
			}
		}

		PS_MissionDataManager statsMgr = PS_MissionDataManager.GetInstance();
		if (statsMgr)
			record.stats = statsMgr.CaptureContinuation_S();

		set<int> seenGroups = new set<int>();
		array<PS_PlayableContainer> playables = pm.GetPlayablesSorted();
		int sortIdx = 0;
		foreach (PS_PlayableContainer container : playables)
		{
			if (!container)
				continue;

			RplId playableId = container.GetRplId();
			SCR_AIGroup playerGroup = pm.GetPlayerGroupByPlayable(playableId);
			if (!playerGroup)
				continue;

			SCR_AIGroup playableGroup = playerGroup.m_BotsGroup;
			if (!playableGroup)
				continue;

			string squadKey = PS_SquadRecord.KeyOf(playableGroup);
			if (squadKey == "")
				continue;

			int groupId = playerGroup.GetGroupID();
			if (!seenGroups.Contains(groupId))
			{
				seenGroups.Insert(groupId);
				PS_SquadRecord squadRec = new PS_SquadRecord();
				squadRec.name = squadKey;
				squadRec.frequency = playerGroup.GetRadioFrequency();
				squadRec.customName = playerGroup.GetCustomName();
				record.squads.Insert(squadRec);
			}

			PS_SlotRecord entry = new PS_SlotRecord();
			entry.name = container.GetName();
			entry.squad = squadKey;
			entry.kia = (container.GetDamageState() == EDamageState.DESTROYED);
			entry.sortKey = sortIdx;
			sortIdx++;

			entry.body = UUID.NULL_UUID;
			PS_PlayableComponent playableComp = container.GetPlayableComponent();
			if (playableComp && playableComp.GetOwner())
				entry.body = GetSystem().GetId(playableComp.GetOwner());
			if (entry.body.IsNull())
				Print(string.Format("[PS_Lobby] Snapshot: slot '%1' body is not tracked by the persistence system", entry.name), LogLevel.WARNING);

			int holderId = pm.GetPlayerByPlayable(playableId);
			entry.locked = (holderId == -2);
			if (holderId > 0)
			{
				entry.holderKey = pm.GetPlayerIdentityGuid_S(holderId, playableId);
				entry.holderName = pm.GetPlayerName(holderId);
				entry.factionKey = pm.GetPlayerFactionKey(holderId);
				if (entry.factionKey == "")
					entry.factionKey = pm.GetPlayerFactionKeyRemembered(holderId);
				if (entry.factionKey == "")
					entry.factionKey = container.GetFactionKey();
				entry.pinned = pm.GetPlayerPin(holderId);
			}
			else
			{
				entry.factionKey = container.GetFactionKey();
			}

			record.slots.Insert(entry);
		}

		context.WriteValue("version", VERSION);
		bool prev = context.EnableTypeDiscriminator(false);
		context.WriteValue("session", record);
		context.EnableTypeDiscriminator(prev);
		return ESerializeResult.OK;
	}

	override bool Deserialize(notnull Managed instance, notnull LoadContext context)
	{
		PS_GameModeCoop gm = PS_GameModeCoop.GetInstance();
		if (!gm)
			return true;

		int version;
		context.ReadValue("version", version);
		if (version != VERSION)
		{
			gm.ReportResumeFailure_S(string.Format("unknown session record version %1", version));
			return true;
		}

		PS_SessionRecord record = new PS_SessionRecord();
		bool prev = context.EnableTypeDiscriminator(false);
		bool ok = context.ReadValue("session", record);
		context.EnableTypeDiscriminator(prev);
		if (!ok)
		{
			gm.ReportResumeFailure_S("session record unreadable");
			return true;
		}

		for (int i = record.slots.Count() - 1; i >= 0; i--)
		{
			if (record.slots[i] && record.slots[i].squad != "")
				continue;

			if (record.slots[i])
				Print(string.Format("[PS_Lobby] Resume: slot %1 has no mission squad, its body stays a plain character", record.slots[i].name), LogLevel.WARNING);
			record.slots.RemoveOrdered(i);
		}

		gm.SetResumeRecord_S(record);

		foreach (PS_SlotRecord slot : record.slots)
		{
			if (slot.body.IsNull())
			{
				gm.ReportResumeFailure_S(string.Format("slot %1 has no persistence id", slot.name));
				continue;
			}

			PersistenceWhenAvailableTask task(OnBodyAvailable, slot);
			GetSystem().WhenAvailable(slot.body, task);
		}

		return true;
	}

	protected static void OnBodyAvailable(Managed instance, PersistenceDeferredDeserializeTask task, bool expired, Managed context)
	{
		PS_SlotRecord record = PS_SlotRecord.Cast(context);
		PS_GameModeCoop gm = PS_GameModeCoop.GetInstance();
		if (!record || !gm)
			return;

		IEntity body = IEntity.Cast(instance);
		if (expired || !body)
		{
			gm.ReportResumeFailure_S(string.Format("slot %1 body never became available", record.name));
			return;
		}

		PS_PlayableComponent playable = PS_PlayableComponent.Cast(body.FindComponent(PS_PlayableComponent));
		if (!playable)
		{
			gm.ReportResumeFailure_S(string.Format("slot %1 body has no playable component", record.name));
			return;
		}

		Print(string.Format("[PS_Lobby] Resume: slot %1 body available at %2", record.name, body.GetOrigin().ToString()), LogLevel.NORMAL);
		playable.BeginResume(record.squad, record.sortKey, record.kia);
	}
}
