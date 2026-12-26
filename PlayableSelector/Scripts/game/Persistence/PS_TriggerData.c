//! @brief Serializable state for core PS_PolyZoneObjectiveTrigger* entities.
class PS_CoreTriggerRecord
{
	string key;
	bool afterGame;

	// Capture trigger
	FactionKey currentFaction;
	ref array<FactionKey> factionKeys = {};
	ref array<float> factionTimers = {};

	// Presence trigger
	bool presenceInitialized;
	int presenceLastCount = -1;
	bool presenceWasInHardFreeze;
	bool presenceOneTimeDone;

	// Destroy trigger
	float destroyedPercent;
	int searchTimes;
}

//! @brief Addon-agnostic persistence adapter contract for optional mission module addons (Principle V).
class PS_IPersistentModule : Managed
{
	string GetPersistenceKey()
	{
		return "";
	}

	bool SaveModuleState(notnull JsonSaveContext context)
	{
		return false;
	}

	bool LoadModuleState(notnull JsonLoadContext context)
	{
		return false;
	}
}

//! @brief Central server-side registry collecting persistent module adapters from any loaded addon without cross-addon references.
class PS_ModulePersistenceRegistry
{
	protected static ref array<ref PS_IPersistentModule> s_aModules = {};

	static void Register(notnull PS_IPersistentModule module)
	{
		if (!s_aModules.Contains(module))
			s_aModules.Insert(module);
	}

	static void Unregister(PS_IPersistentModule module)
	{
		if (module)
			s_aModules.RemoveItem(module);
	}

	static void GetAll(out notnull array<PS_IPersistentModule> outModules)
	{
		outModules.Clear();
		foreach (PS_IPersistentModule module : s_aModules)
		{
			if (module)
				outModules.Insert(module);
		}
	}

	static PS_IPersistentModule FindByKey(string key)
	{
		if (key == "")
			return null;

		foreach (PS_IPersistentModule module : s_aModules)
		{
			if (module && module.GetPersistenceKey() == key)
				return module;
		}
		return null;
	}

	static void Clear()
	{
		s_aModules.Clear();
	}
}

class PS_ModuleRecord
{
	string key;
	string json;
}

class PS_TriggerData : PersistentState
{
	protected ref map<string, bool> m_mPendingObjectives;
	protected ref array<ref PS_CoreTriggerRecord> m_aPendingTriggers;
	protected ref array<ref PS_ModuleRecord> m_aPendingModules;

	void SetPending(map<string, bool> objectives, array<ref PS_CoreTriggerRecord> triggers, array<ref PS_ModuleRecord> modules)
	{
		m_mPendingObjectives = objectives;
		m_aPendingTriggers = triggers;
		m_aPendingModules = modules;
	}

	void ApplyNow_S()
	{
		if (m_mPendingObjectives)
		{
			PS_ObjectiveManager objMgr = PS_ObjectiveManager.GetInstance();
			if (objMgr)
			{
				objMgr.RestoreStates_S(m_mPendingObjectives);
				m_mPendingObjectives = null;
			}
		}

		if (m_aPendingTriggers)
		{
			int appliedTriggers = 0;
			array<PS_PolyZoneObjectiveTrigger> triggers = PS_PolyZoneObjectiveTrigger.GetAllTriggers();
			foreach (PS_CoreTriggerRecord rec : m_aPendingTriggers)
			{
				if (!rec)
					continue;

				foreach (PS_PolyZoneObjectiveTrigger trig : triggers)
				{
					if (trig && trig.GetPersistenceKey() == rec.key)
					{
						trig.LoadTriggerState_S(rec);
						appliedTriggers++;
						break;
					}
				}
			}
			Print(string.Format("[PS_Lobby] Resume: %1 core trigger record(s) applied", appliedTriggers), LogLevel.NORMAL);
			m_aPendingTriggers = null;
		}

		if (m_aPendingModules)
		{
			int appliedModules = 0;
			array<ref PS_ModuleRecord> remaining = {};
			foreach (PS_ModuleRecord modRec : m_aPendingModules)
			{
				if (!modRec)
					continue;

				PS_IPersistentModule mod = PS_ModulePersistenceRegistry.FindByKey(modRec.key);
				if (!mod)
				{
					remaining.Insert(modRec);
					continue;
				}

				JsonLoadContext loadCtx = new JsonLoadContext();
				if (loadCtx.LoadFromString(modRec.json))
				{
					if (mod.LoadModuleState(loadCtx))
						appliedModules++;
				}
			}
			Print(string.Format("[PS_Lobby] Resume: %1 mission module record(s) applied (%2 pending)", appliedModules, remaining.Count()), LogLevel.NORMAL);
			if (remaining.IsEmpty())
				m_aPendingModules = null;
			else
				m_aPendingModules = remaining;
		}
	}

	void HandleStateChange(EPersistenceSystemState oldState, EPersistenceSystemState newState)
	{
		if (newState != EPersistenceSystemState.ACTIVE)
			return;

		SCR_PersistenceSystem scripted = SCR_PersistenceSystem.GetScriptedInstance();
		if (scripted)
			scripted.GetOnStateChanged().Remove(HandleStateChange);

		ApplyNow_S();
		if (m_aPendingModules)
		{
			foreach (PS_ModuleRecord modRec : m_aPendingModules)
			{
				if (modRec)
					Print(string.Format("[PS_Lobby] Resume: no module named '%1' in this world, record dropped", modRec.key), LogLevel.WARNING);
			}
			m_aPendingModules = null;
		}
	}
}

class PS_TriggerSerializer : ScriptedStateSerializer
{
	static const int VERSION = 1;

	override static typename GetTargetType()
	{
		return PS_TriggerData;
	}

	override ESerializeResult Serialize(notnull Managed instance, notnull SaveContext context)
	{
		PS_GameModeCoop gm = PS_GameModeCoop.GetInstance();
		if (!gm || gm.GetState() != SCR_EGameModeState.GAME)
			return ESerializeResult.DEFAULT;

		array<string> objKeys = {};
		array<bool> objVals = {};
		PS_ObjectiveManager objMgr = PS_ObjectiveManager.GetInstance();
		if (objMgr)
		{
			map<string, bool> objMap = new map<string, bool>();
			objMgr.CaptureStates_S(objMap);
			foreach (string k, bool v : objMap)
			{
				objKeys.Insert(k);
				objVals.Insert(v);
			}
		}

		array<ref PS_CoreTriggerRecord> trigRecords = {};
		foreach (PS_PolyZoneObjectiveTrigger trig : PS_PolyZoneObjectiveTrigger.GetAllTriggers())
		{
			if (!trig)
				continue;

			PS_CoreTriggerRecord rec = new PS_CoreTriggerRecord();
			if (trig.SaveTriggerState_S(rec))
				trigRecords.Insert(rec);
		}

		array<ref PS_ModuleRecord> modRecords = {};
		array<PS_IPersistentModule> modules = {};
		PS_ModulePersistenceRegistry.GetAll(modules);
		foreach (PS_IPersistentModule mod : modules)
		{
			if (!mod)
				continue;

			string key = mod.GetPersistenceKey();
			if (key == "")
				continue;

			JsonSaveContext jsonCtx = new JsonSaveContext();
			if (!mod.SaveModuleState(jsonCtx))
				continue;

			PS_ModuleRecord modRec = new PS_ModuleRecord();
			modRec.key = key;
			modRec.json = jsonCtx.SaveToString();
			modRecords.Insert(modRec);
		}

		if (objKeys.IsEmpty() && trigRecords.IsEmpty() && modRecords.IsEmpty())
			return ESerializeResult.DEFAULT;

		context.WriteValue("version", VERSION);
		context.WriteValue("objectiveKeys", objKeys);
		context.WriteValue("objectiveVals", objVals);

		bool prev = context.EnableTypeDiscriminator(false);
		context.WriteValue("triggers", trigRecords);
		context.WriteValue("modules", modRecords);
		context.EnableTypeDiscriminator(prev);

		return ESerializeResult.OK;
	}

	override bool Deserialize(notnull Managed instance, notnull LoadContext context)
	{
		PS_TriggerData state = PS_TriggerData.Cast(instance);
		if (!state)
			return true;

		int version;
		context.ReadValue("version", version);
		if (version != VERSION)
		{
			Print(string.Format("[PS_Lobby] Resume: trigger record version %1 unknown, triggers start fresh", version), LogLevel.WARNING);
			return true;
		}

		array<string> objKeys = {};
		array<bool> objVals = {};
		context.ReadValue("objectiveKeys", objKeys);
		context.ReadValue("objectiveVals", objVals);

		map<string, bool> objMap = new map<string, bool>();
		int objCount = Math.Min(objKeys.Count(), objVals.Count());
		for (int i = 0; i < objCount; i++)
		{
			objMap.Set(objKeys[i], objVals[i]);
		}

		array<ref PS_CoreTriggerRecord> trigRecords = {};
		array<ref PS_ModuleRecord> modRecords = {};
		bool prev = context.EnableTypeDiscriminator(false);
		context.ReadValue("triggers", trigRecords);
		context.ReadValue("modules", modRecords);
		context.EnableTypeDiscriminator(prev);

		state.SetPending(objMap, trigRecords, modRecords);

		PersistenceSystem persistence = PersistenceSystem.GetInstance();
		if (persistence && persistence.GetState() == EPersistenceSystemState.ACTIVE)
		{
			state.ApplyNow_S();
		}
		else
		{
			SCR_PersistenceSystem scripted = SCR_PersistenceSystem.Cast(GetSystem());
			if (scripted)
				scripted.GetOnStateChanged().Insert(state.HandleStateChange);
		}

		return true;
	}
}
