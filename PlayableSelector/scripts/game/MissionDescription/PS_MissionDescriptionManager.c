class PS_MissionDescriptionManagerClass : ScriptComponentClass
{
	
}

class PS_MissionDescriptionManager : ScriptComponent
{
	PS_MissionDescription m_ObjectivesDescription;
	ref array<PS_MissionDescription> m_aDescriptions = new array<PS_MissionDescription>();

	protected const ResourceName DESCRIPTION_PREFAB = "{3136BE42592F3B1B}PrefabsEditable/MissionDescription/EditableMissionDescription.et";
	protected const ResourceName UNIFORMS_DESCRIPTION_LAYOUT = "{A8D4102F5C7E9B10}UI/MissionDescription/DescriptionUniforms.layout";
	protected PS_MissionDescription m_UniformsPage;

	override void OnPostInit(IEntity owner)
	{
		super.OnPostInit(owner);
		if (!GetGame().InPlayMode())
			return;

		GetGame().GetCallqueue().Call(EnsureBriefingUniformsPage_S);
	}

	override void OnDelete(IEntity owner)
	{
		GetGame().GetCallqueue().Remove(EnsureBriefingUniformsPage_S);
		super.OnDelete(owner);
	}

	protected void EnsureBriefingUniformsPage_S()
	{
		PS_GameModeCoop mode = PS_GameModeCoop.Cast(GetGame().GetGameMode());
		if (!mode || !mode.IsBriefingUniformsEnabled() || !Replication.IsServer() || m_UniformsPage)
			return;

		Resource descResource = Resource.Load(DESCRIPTION_PREFAB);
		if (!descResource || !descResource.IsValid())
			return;

		m_UniformsPage = PS_MissionDescription.Cast(GetGame().SpawnEntityPrefab(descResource));
		if (!m_UniformsPage)
			return;

		m_UniformsPage.SetTitle("#PS-Description_HeaderUniforms");
		m_UniformsPage.SetLayout(UNIFORMS_DESCRIPTION_LAYOUT);
		m_UniformsPage.SetShowForAnyFaction(true);
		m_UniformsPage.SetVisibleForEmptyFaction(true);
		m_UniformsPage.SetAutoUniformsPage(true);
		m_UniformsPage.SetOrder(mode.GetUniformsPageOrder());
		m_UniformsPage.RegisterToDescriptionManager();
	}
	
	void RegisterDescription(PS_MissionDescription mapDescription)
	{
		if (!m_aDescriptions.Contains(mapDescription))
			m_aDescriptions.Insert(mapDescription);
	}
	void UnregisterDescription(PS_MissionDescription mapDescription)
	{
		m_aDescriptions.RemoveItem(mapDescription);
	}
	
	void GetDescriptions(out array<PS_MissionDescription> descriptionsOut)
	{
		foreach(PS_MissionDescription description: m_aDescriptions)
		{
			descriptionsOut.Insert(description);
		}
	}
	
	// more singletons for singletons god, make our spagetie kingdom great
	static PS_MissionDescriptionManager GetInstance() 
	{
		BaseGameMode gameMode = GetGame().GetGameMode();
		if (gameMode)
			return PS_MissionDescriptionManager.Cast(gameMode.FindComponent(PS_MissionDescriptionManager));
		else
			return null;
	}
}