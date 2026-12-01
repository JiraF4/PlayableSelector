[BaseContainerProps(), BaseContainerCustomTitleField("m_sAllianceId")]
class PS_AllianceGroup
{
	[Attribute("", UIWidgets.EditBox, "Unique alliance identifier (non-empty)")]
	string m_sAllianceId;

	[Attribute("", UIWidgets.EditBox, "Display name shown in lobby header and faction tags; falls back to m_sAllianceId if empty")]
	string m_sAllianceName;

	[Attribute("", UIWidgets.ResourceNamePicker, "Optional flag texture shown in lobby alliance header", "edds imageset")]
	ResourceName m_sAllianceFlag;

	[Attribute("1 1 1 1", UIWidgets.ColorPicker, "Header accent color")]
	ref Color m_AllianceColor;

	[Attribute("1", UIWidgets.CheckBox, "Share faction-restricted static map markers with allied factions")]
	bool m_bShareMarkers = true;

	[Attribute("1", UIWidgets.CheckBox, "Provide shared alliance voice room during briefing")]
	bool m_bSharedBriefing = true;

	[Attribute("", UIWidgets.Auto, "Faction keys belonging to this alliance")]
	ref array<FactionKey> m_aFactionKeys;

	string GetDisplayName()
	{
		if (m_sAllianceName != "")
			return m_sAllianceName;
		return m_sAllianceId;
	}
}

[ComponentEditorProps(category: "GameScripted/GameMode/Components", description: "Static faction alliances configuration", color: "0 0 255 255", icon: HYBRID_COMPONENT_ICON)]
class PS_AllianceManagerComponentClass : ScriptComponentClass
{
}

//! @brief Holds validated static faction alliances replicated once on JIP.
class PS_AllianceManagerComponent : ScriptComponent
{
	[Attribute("", UIWidgets.Auto, "Static faction alliances configured for this mission", category: "Alliances")]
	protected ref array<ref PS_AllianceGroup> m_aAlliances;

	[Attribute("0", UIWidgets.CheckBox, "Sync mutual friendly relations inside each alliance via SCR_FactionManager (and update AI targets once)", category: "Alliances")]
	protected bool m_bSyncEngineRelations;

	protected static PS_AllianceManagerComponent s_Instance;
	protected static ref ScriptInvoker s_OnAlliancesReady = new ScriptInvoker();

	protected ref array<ref PS_AllianceGroup> m_aValidatedAlliances = {};
	protected ref map<FactionKey, string> m_mFactionToAlliance = new map<FactionKey, string>();
	protected ref map<string, ref PS_AllianceGroup> m_mAlliancesById = new map<string, ref PS_AllianceGroup>();
	protected bool m_bConfigReady;
	protected int m_iInitRetries = 0;

	static PS_AllianceManagerComponent GetInstance()
	{
		return s_Instance;
	}

	//! Fires once configuration is validated (server) or loaded via RplLoad (client).
	static ScriptInvoker GetOnAlliancesReady()
	{
		return s_OnAlliancesReady;
	}

	bool IsReady()
	{
		return m_bConfigReady;
	}

	bool IsEngineRelationsSyncEnabled()
	{
		return m_bSyncEngineRelations;
	}

	override protected void OnPostInit(IEntity owner)
	{
		super.OnPostInit(owner);
		if (!GetGame().InPlayMode())
			return;

		if (s_Instance && s_Instance != this)
		{
			Print("[PS_Alliance] Duplicate PS_AllianceManagerComponent detected; ignoring secondary instance.", LogLevel.WARNING);
			return;
		}

		s_Instance = this;
		SetEventMask(owner, EntityEvent.INIT);
	}

	override protected void EOnInit(IEntity owner)
	{
		super.EOnInit(owner);
		if (!GetGame().InPlayMode() || s_Instance != this)
			return;

		if (Replication.IsServer())
		{
			GetGame().GetCallqueue().Remove(InitializeServer_S);
			GetGame().GetCallqueue().CallLater(InitializeServer_S, 0, false);
		}
	}

	protected void InitializeServer_S()
	{
		if (!Replication.IsServer() || m_bConfigReady)
			return;

		if (!ValidateConfiguration_S())
		{
			if (m_iInitRetries < 20)
			{
				m_iInitRetries++;
				GetGame().GetCallqueue().CallLater(InitializeServer_S, 50, false);
				return;
			}
			Print("[PS_Alliance] FactionManager missing after retries; finalizing empty alliance config.", LogLevel.WARNING);
			m_bConfigReady = true;
		}

		if (m_bSyncEngineRelations)
			ApplyEngineRelations();

		s_OnAlliancesReady.Invoke(this);
	}

	override void OnDelete(IEntity owner)
	{
		if (GetGame() && GetGame().GetCallqueue())
		{
			GetGame().GetCallqueue().Remove(InitializeServer_S);
			GetGame().GetCallqueue().Remove(ApplyEngineRelations);
		}

		m_aValidatedAlliances.Clear();
		m_mFactionToAlliance.Clear();
		m_mAlliancesById.Clear();
		m_bConfigReady = false;

		if (s_Instance == this)
			s_Instance = null;

		super.OnDelete(owner);
	}

	protected bool ValidateConfiguration_S()
	{
		m_aValidatedAlliances.Clear();
		m_mFactionToAlliance.Clear();
		m_mAlliancesById.Clear();

		FactionManager fm = GetGame().GetFactionManager();
		if (!fm)
		{
			Print("[PS_Alliance] FactionManager missing during alliance validation; deferring.", LogLevel.WARNING);
			return false;
		}

		if (m_aAlliances)
		{
			foreach (PS_AllianceGroup rawGroup : m_aAlliances)
			{
				if (!rawGroup)
					continue;

				if (rawGroup.m_sAllianceId == "")
				{
					Print("[PS_Alliance] Skipping alliance group with empty ID.", LogLevel.WARNING);
					continue;
				}

				if (m_mAlliancesById.Contains(rawGroup.m_sAllianceId))
				{
					Print(string.Format("[PS_Alliance] Duplicate alliance ID '%1'; skipping.", rawGroup.m_sAllianceId), LogLevel.WARNING);
					continue;
				}

				PS_AllianceGroup validGroup = new PS_AllianceGroup();
				validGroup.m_sAllianceId = rawGroup.m_sAllianceId;
				validGroup.m_sAllianceName = rawGroup.m_sAllianceName;
				validGroup.m_sAllianceFlag = rawGroup.m_sAllianceFlag;
				if (rawGroup.m_AllianceColor)
					validGroup.m_AllianceColor = Color.FromInt(rawGroup.m_AllianceColor.PackToInt());
				else
					validGroup.m_AllianceColor = Color.FromInt(0xFFFFFFFF);
				validGroup.m_bShareMarkers = rawGroup.m_bShareMarkers;
				validGroup.m_bSharedBriefing = rawGroup.m_bSharedBriefing;
				validGroup.m_aFactionKeys = {};

				if (rawGroup.m_aFactionKeys)
				{
					foreach (FactionKey key : rawGroup.m_aFactionKeys)
					{
						if (key == "")
						{
							Print(string.Format("[PS_Alliance] Empty faction key in alliance '%1'; skipping.", validGroup.m_sAllianceId), LogLevel.WARNING);
							continue;
						}

						if (!fm.GetFactionByKey(key))
						{
							Print(string.Format("[PS_Alliance] Unknown faction key '%1' in alliance '%2'; skipping.", key, validGroup.m_sAllianceId), LogLevel.WARNING);
							continue;
						}

						string existingAlliance;
						if (m_mFactionToAlliance.Find(key, existingAlliance))
						{
							Print(string.Format("[PS_Alliance] Faction '%1' already assigned to alliance '%2'; ignoring assignment to '%3'.", key, existingAlliance, validGroup.m_sAllianceId), LogLevel.WARNING);
							continue;
						}

						validGroup.m_aFactionKeys.Insert(key);
						m_mFactionToAlliance.Set(key, validGroup.m_sAllianceId);
					}
				}

				m_aValidatedAlliances.Insert(validGroup);
				m_mAlliancesById.Set(validGroup.m_sAllianceId, validGroup);
			}
		}

		m_bConfigReady = true;
		return true;
	}

	//! Idempotent: safe on both authority (deferred once) and JIP clients (after RplLoad).
	void ApplyEngineRelations()
	{
		if (!m_bSyncEngineRelations || !m_bConfigReady)
			return;

		SCR_FactionManager fm = SCR_FactionManager.Cast(GetGame().GetFactionManager());
		if (!fm)
		{
			if (!Replication.IsServer())
				GetGame().GetCallqueue().CallLater(ApplyEngineRelations, 0, false);
			return;
		}

		bool changed = false;
		foreach (PS_AllianceGroup group : m_aValidatedAlliances)
		{
			if (!group || !group.m_aFactionKeys || group.m_aFactionKeys.Count() < 2)
				continue;

			int keyCount = group.m_aFactionKeys.Count();
			for (int i = 0; i < keyCount; i++)
			{
				SCR_Faction factionA = SCR_Faction.Cast(fm.GetFactionByKey(group.m_aFactionKeys[i]));
				if (!factionA)
					continue;

				for (int j = i + 1; j < keyCount; j++)
				{
					SCR_Faction factionB = SCR_Faction.Cast(fm.GetFactionByKey(group.m_aFactionKeys[j]));
					if (!factionB)
						continue;

					if (!factionA.DoCheckIfFactionFriendly(factionB) || !factionB.DoCheckIfFactionFriendly(factionA))
					{
						fm.SetFactionsFriendly(factionA, factionB, -1, false);
						changed = true;
					}
				}
			}
		}

		if (changed && Replication.IsServer())
			SCR_FactionManager.RequestUpdateAllTargetsFactions();
	}

	string GetAllianceId(FactionKey factionKey)
	{
		if (!m_bConfigReady || factionKey == "")
			return "";

		string allianceId;
		m_mFactionToAlliance.Find(factionKey, allianceId);
		return allianceId;
	}

	PS_AllianceGroup GetAllianceById(string allianceId)
	{
		if (!m_bConfigReady || allianceId == "")
			return null;

		PS_AllianceGroup group;
		m_mAlliancesById.Find(allianceId, group);
		return group;
	}

	PS_AllianceGroup GetAllianceByFaction(FactionKey factionKey)
	{
		return GetAllianceById(GetAllianceId(factionKey));
	}

	void GetValidatedAlliances(notnull array<PS_AllianceGroup> outAlliances)
	{
		outAlliances.Clear();
		if (!m_bConfigReady)
			return;

		foreach (PS_AllianceGroup group : m_aValidatedAlliances)
		{
			if (group)
				outAlliances.Insert(group);
		}
	}

	static bool IsConfigAvailable()
	{
		return !s_Instance || s_Instance.m_bConfigReady;
	}

	//! Same valid non-empty keys remain allied even without a placed manager;
	//! empty or unknown faction keys never grant alliance access.
	static bool AreFactionsAllied(FactionKey factionA, FactionKey factionB)
	{
		if (factionA == "" || factionB == "")
			return false;

		FactionManager fm = GetGame().GetFactionManager();
		if (!fm || !fm.GetFactionByKey(factionA) || !fm.GetFactionByKey(factionB))
			return false;

		if (factionA == factionB)
			return true;

		if (!s_Instance || !s_Instance.m_bConfigReady)
			return false;

		string allianceA = s_Instance.GetAllianceId(factionA);
		if (allianceA == "")
			return false;

		return allianceA == s_Instance.GetAllianceId(factionB);
	}

	//! Respects m_bShareMarkers for cross-faction marker sharing while preserving own-faction access.
	static bool CanShareMarkersBetween(FactionKey factionA, FactionKey factionB)
	{
		if (factionA == "" || factionB == "")
			return false;

		FactionManager fm = GetGame().GetFactionManager();
		if (!fm || !fm.GetFactionByKey(factionA) || !fm.GetFactionByKey(factionB))
			return false;

		if (factionA == factionB)
			return true;

		if (!s_Instance || !s_Instance.m_bConfigReady)
			return false;

		string allianceId = s_Instance.GetAllianceId(factionA);
		if (allianceId == "" || allianceId != s_Instance.GetAllianceId(factionB))
			return false;

		PS_AllianceGroup group = s_Instance.GetAllianceById(allianceId);
		return group && group.m_bShareMarkers;
	}

	static bool IsSharedBriefingEnabled(string allianceId)
	{
		if (!s_Instance || !s_Instance.m_bConfigReady || allianceId == "")
			return false;

		PS_AllianceGroup group = s_Instance.GetAllianceById(allianceId);
		return group && group.m_bSharedBriefing && group.m_aFactionKeys && !group.m_aFactionKeys.IsEmpty();
	}

	override bool RplSave(ScriptBitWriter writer)
	{
		if (!m_bConfigReady)
			ValidateConfiguration_S();

		writer.WriteBool(m_bSyncEngineRelations);

		int count = m_aValidatedAlliances.Count();
		writer.WriteInt(count);
		for (int i = 0; i < count; i++)
		{
			PS_AllianceGroup group = m_aValidatedAlliances[i];
			writer.WriteString(group.m_sAllianceId);
			writer.WriteString(group.m_sAllianceName);
			writer.WriteString(group.m_sAllianceFlag);

			int packedColor = 0xFFFFFFFF;
			if (group.m_AllianceColor)
				packedColor = group.m_AllianceColor.PackToInt();
			writer.WriteInt(packedColor);

			writer.WriteBool(group.m_bShareMarkers);
			writer.WriteBool(group.m_bSharedBriefing);

			int keyCount = 0;
			if (group.m_aFactionKeys)
				keyCount = group.m_aFactionKeys.Count();
			writer.WriteInt(keyCount);
			for (int k = 0; k < keyCount; k++)
			{
				writer.WriteString(group.m_aFactionKeys[k]);
			}
		}

		return true;
	}

	override bool RplLoad(ScriptBitReader reader)
	{
		if (!s_Instance)
			s_Instance = this;

		m_aValidatedAlliances.Clear();
		m_mFactionToAlliance.Clear();
		m_mAlliancesById.Clear();

		reader.ReadBool(m_bSyncEngineRelations);

		int count;
		reader.ReadInt(count);
		for (int i = 0; i < count; i++)
		{
			PS_AllianceGroup group = new PS_AllianceGroup();
			reader.ReadString(group.m_sAllianceId);
			reader.ReadString(group.m_sAllianceName);

			string flagPath;
			reader.ReadString(flagPath);
			group.m_sAllianceFlag = flagPath;

			int packedColor;
			reader.ReadInt(packedColor);
			group.m_AllianceColor = Color.FromInt(packedColor);

			reader.ReadBool(group.m_bShareMarkers);
			reader.ReadBool(group.m_bSharedBriefing);

			int keyCount;
			reader.ReadInt(keyCount);
			group.m_aFactionKeys = {};
			for (int k = 0; k < keyCount; k++)
			{
				string fKey;
				reader.ReadString(fKey);
				group.m_aFactionKeys.Insert(fKey);
				if (fKey != "" && !m_mFactionToAlliance.Contains(fKey))
					m_mFactionToAlliance.Set(fKey, group.m_sAllianceId);
			}

			if (group.m_sAllianceId != "" && !m_mAlliancesById.Contains(group.m_sAllianceId))
			{
				m_aValidatedAlliances.Insert(group);
				m_mAlliancesById.Set(group.m_sAllianceId, group);
			}
		}

		m_bConfigReady = true;

		if (m_bSyncEngineRelations)
			ApplyEngineRelations();

		s_OnAlliancesReady.Invoke(this);
		return true;
	}
}
