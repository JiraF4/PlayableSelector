

class PS_MissionDescriptionHeadersListUI : ScriptedWidgetComponent
{
	protected ResourceName m_rHeaderLayout = "{724F2A3021D3BFAD}UI/MissionDescription/MissionDescriptionSelector.layout";
	
	protected VerticalLayoutWidget m_vMissionDescriptionList;
	protected Widget m_wRoot;
	protected ref array<PS_MissionDescription> m_aDisplayedDescriptions = {};
	protected bool m_bSubscribedToRoster;
	
	override void HandlerAttached(Widget w)
	{
		m_vMissionDescriptionList = VerticalLayoutWidget.Cast(w.FindAnyWidget("MissionDescriptionList"));
		if (!GetGame().InPlayMode())
			return;
		m_wRoot = w;
		SubscribeToRosterEvents();
		GetGame().GetCallqueue().CallLater(FillList, 0, false);
	}

	override void HandlerDeattached(Widget w)
	{
		if (GetGame() && GetGame().GetCallqueue())
		{
			GetGame().GetCallqueue().Remove(FillList);
			GetGame().GetCallqueue().Remove(RefreshList);
		}
		UnsubscribeFromRosterEvents();
		m_aDisplayedDescriptions.Clear();
		super.HandlerDeattached(w);
	}

	protected void SubscribeToRosterEvents()
	{
		if (m_bSubscribedToRoster)
			return;

		PS_PlayableManager playableManager = PS_PlayableManager.GetInstance();
		if (!playableManager)
			return;

		playableManager.GetOnPlayableRegistered().Insert(OnRosterPlayableChanged);
		playableManager.GetOnPlayableUnregistered().Insert(OnRosterPlayableChanged);
		playableManager.GetOnPlayableChangeGroup().Insert(OnRosterGroupChanged);
		playableManager.GetOnFactionChange().Insert(OnRosterFactionChanged);
		m_bSubscribedToRoster = true;
	}

	protected void UnsubscribeFromRosterEvents()
	{
		if (!m_bSubscribedToRoster)
			return;
		m_bSubscribedToRoster = false;

		PS_PlayableManager playableManager = PS_PlayableManager.GetInstance();
		if (!playableManager)
			return;

		playableManager.GetOnPlayableRegistered().Remove(OnRosterPlayableChanged);
		playableManager.GetOnPlayableUnregistered().Remove(OnRosterPlayableChanged);
		playableManager.GetOnPlayableChangeGroup().Remove(OnRosterGroupChanged);
		playableManager.GetOnFactionChange().Remove(OnRosterFactionChanged);
	}

	protected void OnRosterPlayableChanged(RplId id, PS_PlayableContainer playableComponent)
	{
		ScheduleRefresh();
	}

	protected void OnRosterGroupChanged(RplId id, PS_PlayableContainer playableComponent, SCR_AIGroup aiGroup)
	{
		ScheduleRefresh();
	}

	protected void OnRosterFactionChanged(int playerId, FactionKey factionKey, FactionKey factionKeyOld)
	{
		ScheduleRefresh();
	}

	protected void ScheduleRefresh()
	{
		if (!GetGame() || !GetGame().GetCallqueue())
			return;
		GetGame().GetCallqueue().Remove(RefreshList);
		GetGame().GetCallqueue().CallLater(RefreshList, 150, false);
	}

	protected void CollectVisibleDescriptions(out notnull array<PS_MissionDescription> outDescriptions)
	{
		outDescriptions.Clear();

		PS_PlayableManager playableManager = PS_PlayableManager.GetInstance();
		PlayerController currentPlayerController = GetGame().GetPlayerController();
		if (!playableManager || !currentPlayerController)
			return;

		int currentPlayerId = currentPlayerController.GetPlayerId();
		FactionKey factionKey = playableManager.GetPlayerFactionKey(currentPlayerId);

		PS_MissionDescriptionManager missionDescriptionManager = PS_MissionDescriptionManager.GetInstance();
		if (!missionDescriptionManager)
			return;

		array<PS_MissionDescription> descriptions = new array<PS_MissionDescription>;
		missionDescriptionManager.GetDescriptions(descriptions);

		PS_ObjectiveManager objectiveManager = PS_ObjectiveManager.GetInstance();
		bool foldObjectives = objectiveManager && objectiveManager.UsesGroupedBriefingPage();

		PS_SpawnMarkersComponent spawnMarkers = PS_SpawnMarkersComponent.GetInstance();

		foreach (PS_MissionDescription description : descriptions)
		{
			if (!description)
				continue;

			// Every objective lives on the generated Objectives page, its authored text included, so
			// no objective entity adds a folder of its own.
			if (foldObjectives && PS_Objective.Cast(description))
				continue;

			// The generated page carries no replicated body, so an empty roster for this viewer means
			// nothing to show: drop the folder instead of opening it onto a blank page.
			if (description.IsAutoObjectivesPage() && objectiveManager && objectiveManager.BuildBriefingMarkup(factionKey) == "")
				continue;

			if (description.IsAutoSquadRosterPage() && (!spawnMarkers || spawnMarkers.BuildBriefingRosterMarkup(factionKey) == ""))
				continue;

			if (description.IsAutoUniformsPage() && !PS_MissionDescriptionUniformsUI.HasAnyCards(factionKey))
				continue;

			if (!description.GetVisibleForFaction(factionKey) && factionKey != "")
				continue;
			if (!description.GetVisibleForEmptyFaction() && factionKey == "")
				continue;

			outDescriptions.Insert(description);
		}
	}

	void RefreshList()
	{
		if (!m_vMissionDescriptionList)
			return;

		array<PS_MissionDescription> visible = {};
		CollectVisibleDescriptions(visible);

		bool same = (visible.Count() == m_aDisplayedDescriptions.Count());
		if (same)
		{
			for (int i = 0; i < visible.Count(); i++)
			{
				if (visible[i] != m_aDisplayedDescriptions[i])
				{
					same = false;
					break;
				}
			}
		}

		if (same)
			return;

		FillList();
	}
	
	void FillList()
	{
		if (!m_vMissionDescriptionList || !m_wRoot)
			return;

		while (m_vMissionDescriptionList.GetChildren())
		{
			m_vMissionDescriptionList.GetChildren().RemoveFromHierarchy();
		}

		array<PS_MissionDescription> visible = {};
		CollectVisibleDescriptions(visible);
		m_aDisplayedDescriptions = visible;

		PS_MissionDescriptionContentUI currentHandlerContent = PS_MissionDescriptionContentUI.Cast(m_wRoot.FindHandler(PS_MissionDescriptionContentUI));
		PS_MissionDescriptionUI missionUI = null;
		if (currentHandlerContent)
			missionUI = currentHandlerContent.GetMissionUI();

		foreach (PS_MissionDescription description : visible)
		{
			Widget header = GetGame().GetWorkspace().CreateWidgets(m_rHeaderLayout);
			if (!header)
				continue;

			PS_MissionDescriptionSelectorUI handler = PS_MissionDescriptionSelectorUI.Cast(header.FindHandler(PS_MissionDescriptionSelectorUI));
			if (handler)
				handler.SetDescription(description);

			PS_MissionDescriptionContentUI handlerContent = PS_MissionDescriptionContentUI.Cast(header.FindHandler(PS_MissionDescriptionContentUI));
			if (handlerContent && missionUI)
				handlerContent.SetMissionUI(missionUI);

			m_vMissionDescriptionList.AddChild(header);
		}
	}
}