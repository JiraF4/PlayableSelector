

class PS_MissionDescriptionHeadersListUI : ScriptedWidgetComponent
{
	protected ResourceName m_rHeaderLayout = "{724F2A3021D3BFAD}UI/MissionDescription/MissionDescriptionSelector.layout";
	
	protected VerticalLayoutWidget m_vMissionDescriptionList;
	protected Widget m_wRoot;
	
	override void HandlerAttached(Widget w)
	{
		m_vMissionDescriptionList = VerticalLayoutWidget.Cast(w.FindAnyWidget("MissionDescriptionList"));
		if (!GetGame().InPlayMode())
			return;
		m_wRoot = w;
		GetGame().GetCallqueue().CallLater(FillList, false, 0);
	}
	
	void FillList()
	{
		PS_PlayableManager playableManager = PS_PlayableManager.GetInstance();
		if (!playableManager)
			return;
		
		PlayerController currentPlayerController = GetGame().GetPlayerController();
		int currentPlayerId = currentPlayerController.GetPlayerId();
		FactionKey factionKey = playableManager.GetPlayerFactionKey(currentPlayerId);
		Faction faction = GetGame().GetFactionManager().GetFactionByKey(factionKey);
		
		PS_MissionDescriptionManager missionDescriptionManager = PS_MissionDescriptionManager.GetInstance();
		array<PS_MissionDescription> descriptions = new array<PS_MissionDescription>;
		missionDescriptionManager.GetDescriptions(descriptions);
		
		PS_ObjectiveManager objectiveManager = PS_ObjectiveManager.GetInstance();
		bool foldObjectives = objectiveManager && objectiveManager.UsesGroupedBriefingPage();
		
		foreach (PS_MissionDescription description: descriptions)
		{
			// Objectives without authored text live on the generated Objectives page instead of
			// adding one empty folder each; an objective carrying its own text keeps its folder.
			if (foldObjectives && PS_Objective.Cast(description) && description.GetTextData() == "")
				continue;
			
			// The generated page carries no replicated body, so an empty roster for this viewer means
			// nothing to show: drop the folder instead of opening it onto a blank page.
			if (description.IsAutoObjectivesPage() && objectiveManager && objectiveManager.BuildBriefingMarkup(factionKey) == "")
				continue;
			
			if (!description.GetVisibleForFaction(factionKey) && factionKey != "")
				continue;
			if (!description.GetVisibleForEmptyFaction() && factionKey == "")
				continue;
			
			Widget header = GetGame().GetWorkspace().CreateWidgets(m_rHeaderLayout);
			PS_MissionDescriptionSelectorUI handler = PS_MissionDescriptionSelectorUI.Cast(header.FindHandler(PS_MissionDescriptionSelectorUI));
			handler.SetDescription(description);
			
			// Only the generated page derives its content from the roster, so only it can count it.
			if (description.IsAutoObjectivesPage() && objectiveManager)
			{
				int completed;
				int total;
				objectiveManager.GetBriefingProgress(factionKey, completed, total);
				handler.SetProgressSuffix(description.GetTitle(), completed, total);
			}
			
			PS_MissionDescriptionContentUI handlerContent = PS_MissionDescriptionContentUI.Cast(header.FindHandler(PS_MissionDescriptionContentUI));
			PS_MissionDescriptionContentUI currentHandlerContent = PS_MissionDescriptionContentUI.Cast(m_wRoot.FindHandler(PS_MissionDescriptionContentUI));
			handlerContent.SetMissionUI(currentHandlerContent.GetMissionUI());
			
			m_vMissionDescriptionList.AddChild(header);
		}
	}
}