class PS_MissionDescriptionClass : GenericEntityClass
{
}

class PS_MissionDescription : GenericEntity
{
	[Attribute("")]
	string m_sTitle;
	[Attribute("")]
	ResourceName m_sDescriptionLayout;
	[Attribute(defvalue: "", uiwidget: UIWidgets.EditBoxMultiline)]
	string m_sTextData;
	
	[Attribute("")]
	ref array<FactionKey> m_aVisibleForFactions;
	
	[Attribute("")]
	bool m_bEmptyFactionVisibility;
	
	[Attribute("")]
	bool m_bShowForAnyFaction;
	
	[Attribute("")]
	int m_iOrder;
	
	//! Marks the page whose body is generated from the objective roster when it is opened, so the
	//! replicated m_sTextData is ignored. See PS_ObjectiveManager::BuildBriefingMarkup.
	protected bool m_bAutoObjectivesPage;

	//! Marks the page whose body is generated from the playable squad roster when it is opened.
	protected bool m_bAutoSquadRosterPage;

	//! Marks the page whose body displays 3D uniform previews for allied and enemy factions.
	protected bool m_bAutoUniformsPage;
	
	int GetOrder()
	{
		return m_iOrder;
	}
	void SetOrder(int order)
	{
		RPC_SetOrder(order);
		Rpc(RPC_SetOrder, order);
	}
	[RplRpc(RplChannel.Reliable, RplRcver.Broadcast)]
	void RPC_SetOrder(int order)
	{
		m_iOrder = order;
	}
			
	ResourceName GetDescriptionLayout()
	{
		return m_sDescriptionLayout;
	}
	
	bool GetVisibleForFaction(FactionKey factionKey)
	{
		if (m_bShowForAnyFaction) return true;
		return m_aVisibleForFactions.Contains(factionKey);
	}
	// Compatibility shim for dependent addons (PodvalTVTMissions707, abu_fixNullPointerErrors) built against
	// the older map<FactionKey,bool> visibility API. Visibility is now stored as array<FactionKey> (the
	// factions it IS visible for); expose it as a map so old callers - foreach (FactionKey k, bool v :
	// GetVisibleForFactionsRaw()) - keep compiling. Every listed faction maps to true.
	map<FactionKey, bool> GetVisibleForFactionsRaw()
	{
		map<FactionKey, bool> result = new map<FactionKey, bool>();
		if (m_aVisibleForFactions)
		{
			foreach (FactionKey factionKey : m_aVisibleForFactions)
				result.Insert(factionKey, true);
		}
		return result;
	}
	void SetVisibleForFaction(Faction faction, bool visible)
	{
		RPC_SetVisibleForFaction_ByKey(faction.GetFactionKey(), visible);
		Rpc(RPC_SetVisibleForFaction_ByKey, faction.GetFactionKey(), visible);
	}
	[RplRpc(RplChannel.Reliable, RplRcver.Broadcast)]
	protected void RPC_SetVisibleForFaction_ByKey(FactionKey factionKey, bool visible)
	{
		Faction faction = GetGame().GetFactionManager().GetFactionByKey(factionKey);
		if (visible)
			{if (!GetVisibleForFaction(faction.GetFactionKey())) m_aVisibleForFactions.Insert(faction.GetFactionKey());}
		else
			{if (GetVisibleForFaction(faction.GetFactionKey())) m_aVisibleForFactions.RemoveItem(faction.GetFactionKey());}
	}
	
	bool GetVisibleForEmptyFaction()
	{
		return m_bEmptyFactionVisibility;
	}
	void SetVisibleForEmptyFaction(bool visible)
	{
		RPC_SetVisibleForEmptyFaction(visible);
		Rpc(RPC_SetVisibleForEmptyFaction, visible);
	}
	[RplRpc(RplChannel.Reliable, RplRcver.Broadcast)]
	protected void RPC_SetVisibleForEmptyFaction(bool visible)
	{
		m_bEmptyFactionVisibility = visible;
	}
	
	void SetLayout(ResourceName layout)
	{
		m_sDescriptionLayout = layout;
	}
	
	string GetTitle()
	{
		return m_sTitle;
	}
	void SetTitle(string title)
	{
		RPC_SetTitle(title);
		Rpc(RPC_SetTitle, title);
	}
	[RplRpc(RplChannel.Reliable, RplRcver.Broadcast)]
	void RPC_SetTitle(string title)
	{
		m_sTitle = title;
	}
	

	bool GetShowForAnyFaction()
	{
		return m_bShowForAnyFaction;
	}
	void SetShowForAnyFaction(bool enable)
	{
		RPC_SetShowForAnyFaction(enable);
		Rpc(RPC_SetShowForAnyFaction, enable);
	}
	[RplRpc(RplChannel.Reliable, RplRcver.Broadcast)]
	void RPC_SetShowForAnyFaction(bool enable)
	{
		m_bShowForAnyFaction = enable;
	}

	
	string GetTextData()
	{
		return m_sTextData;
	}
	void SetTextData(string textData)
	{
		RPC_SetTextData(textData);
		Rpc(RPC_SetTextData, textData);
	}
	[RplRpc(RplChannel.Reliable, RplRcver.Broadcast)]
	void RPC_SetTextData(string textData)
	{
		m_sTextData = textData;
	}
	
	bool IsAutoObjectivesPage()
	{
		return m_bAutoObjectivesPage;
	}
	void SetAutoObjectivesPage(bool enable)
	{
		RPC_SetAutoObjectivesPage(enable);
		Rpc(RPC_SetAutoObjectivesPage, enable);
	}
	[RplRpc(RplChannel.Reliable, RplRcver.Broadcast)]
	void RPC_SetAutoObjectivesPage(bool enable)
	{
		m_bAutoObjectivesPage = enable;
	}

	bool IsAutoSquadRosterPage()
	{
		return m_bAutoSquadRosterPage;
	}
	void SetAutoSquadRosterPage(bool enable)
	{
		RPC_SetAutoSquadRosterPage(enable);
		Rpc(RPC_SetAutoSquadRosterPage, enable);
	}
	[RplRpc(RplChannel.Reliable, RplRcver.Broadcast)]
	void RPC_SetAutoSquadRosterPage(bool enable)
	{
		m_bAutoSquadRosterPage = enable;
	}

	bool IsAutoUniformsPage()
	{
		return m_bAutoUniformsPage;
	}
	void SetAutoUniformsPage(bool enable)
	{
		RPC_SetAutoUniformsPage(enable);
		Rpc(RPC_SetAutoUniformsPage, enable);
	}
	[RplRpc(RplChannel.Reliable, RplRcver.Broadcast)]
	void RPC_SetAutoUniformsPage(bool enable)
	{
		m_bAutoUniformsPage = enable;
	}
	
	// Main functions
	override protected void EOnInit(IEntity owner)
	{
		if (m_aVisibleForFactions == null)
			m_aVisibleForFactions = new array<FactionKey>();
		// Frame delay for manager init
		GetGame().GetCallqueue().CallLater(RegisterToDescriptionManager);
	}
	void RegisterToDescriptionManager()
	{
		PS_MissionDescriptionManager missionDescriptionManager = PS_MissionDescriptionManager.GetInstance();
		if (!missionDescriptionManager)	
			return;
		missionDescriptionManager.RegisterDescription(this);
	}
	
	void PS_MissionDescription(IEntitySource src, IEntity parent)
	{
		// Enable init event
		SetEventMask(EntityEvent.INIT);
	}
	
	void ~PS_MissionDescription()
	{
		PS_MissionDescriptionManager missionDescriptionManager = PS_MissionDescriptionManager.GetInstance();
		if (!missionDescriptionManager)
			return;
		missionDescriptionManager.UnregisterDescription(this);
	}
	
	// JIP Replication
	override bool RplSave(ScriptBitWriter writer)
	{
		// Pack every changeable variable
		writer.WriteString(m_sTitle);
		writer.WriteString(m_sDescriptionLayout);
		writer.WriteString(m_sTextData);
		writer.WriteBool(m_bEmptyFactionVisibility);
		writer.WriteBool(m_bShowForAnyFaction);
		writer.WriteInt(m_iOrder);
		
		
		string factions = "";
		foreach (FactionKey factionKey: m_aVisibleForFactions)
		{
			if (factions != "") factions += ",";
			factions += factionKey;
		}
		writer.WriteString(factions);
		writer.WriteBool(m_bAutoObjectivesPage);
		writer.WriteBool(m_bAutoSquadRosterPage);
		writer.WriteBool(m_bAutoUniformsPage);
		
		return true;
	}
	override bool RplLoad(ScriptBitReader reader)
	{
		// Unpack every changeable variable
		reader.ReadString(m_sTitle);
		reader.ReadString(m_sDescriptionLayout);
		reader.ReadString(m_sTextData);
		reader.ReadBool(m_bEmptyFactionVisibility);
		reader.ReadBool(m_bShowForAnyFaction);		
		reader.ReadInt(m_iOrder);
		
		string factions;
		reader.ReadString(factions);
		reader.ReadBool(m_bAutoObjectivesPage);
		reader.ReadBool(m_bAutoSquadRosterPage);
		reader.ReadBool(m_bAutoUniformsPage);
		GetGame().GetCallqueue().CallLater(FactionsInit, 0, false, factions);
		
		return true;
	}
	
	void FactionsInit(string factions)
	{
		array<string> outTokens = new array<string>();
		factions.Split(",", outTokens, false);
		foreach (FactionKey factionKey: outTokens)
		{
			m_aVisibleForFactions.Insert(factionKey);
		}
	}
}