//------------------------------------------------------------------------------------------------
[ComponentEditorProps(category: "GameScripted/GameMode/Components", description: "", color: "0 0 255 255", icon: HYBRID_COMPONENT_ICON)]
class PS_ObjectiveManagerClass: ScriptComponentClass
{
	
};


class PS_ObjectiveManager : ScriptComponent
{
	[Attribute()]
	ref array<ref PS_ObjectiveLevel> m_aObjectiveLavels;
	ref array<PS_Objective> m_aObjectives = new array<PS_Objective>();
	
	[Attribute(defvalue: "true", uiwidget: UIWidgets.CheckBox, desc: "Briefing lists objectives on one generated page instead of one folder per objective entity")]
	bool m_bBriefingObjectivesPage;
	
	protected PS_MissionDescription m_BriefingPage;
	
	// more singletons for singletons god, make our spagetie kingdom great
	static PS_ObjectiveManager GetInstance() 
	{
		BaseGameMode gameMode = GetGame().GetGameMode();
		if (gameMode)
			return PS_ObjectiveManager.Cast(gameMode.FindComponent(PS_ObjectiveManager));
		else
			return null;
	}
	
	void GetObjectives(out array<PS_Objective> objectivesOut)
	{
		foreach(PS_Objective objective: m_aObjectives)
		{
			objectivesOut.Insert(objective);
		}
	}
	
	void RegisterObjective(PS_Objective objective)
	{
		bool isInserted = false;
		
		for (int i = 0; i < m_aObjectives.Count(); i++)
		{
			if (m_aObjectives[i].m_iScore < objective.m_iScore)
			{
				m_aObjectives.InsertAt(objective, i);
				isInserted = true;
				break;
			}
		}
		
		if (!isInserted)
			m_aObjectives.Insert(objective);
		
		EnsureBriefingPage();
	}
	
	void UnRegisterObjective(PS_Objective objective)
	{
		m_aObjectives.RemoveItem(objective);
	}
	
	bool UsesGroupedBriefingPage()
	{
		return m_bBriefingObjectivesPage;
	}
	
	/**
	 * @brief Spawns the single briefing folder that carries the generated objective list.
	 * @note The page body is never written here: it is assembled per viewer, so one entity serves
	 * every faction and the folder stays valid while objectives complete.
	 */
	protected void EnsureBriefingPage()
	{
		if (!m_bBriefingObjectivesPage || !Replication.IsServer() || m_BriefingPage)
			return;
		
		Resource descResource = Resource.Load("{3136BE42592F3B1B}PrefabsEditable/MissionDescription/EditableMissionDescription.et");
		if (!descResource)
			return;
		
		m_BriefingPage = PS_MissionDescription.Cast(GetGame().SpawnEntityPrefab(descResource));
		if (!m_BriefingPage)
			return;
		
		m_BriefingPage.SetTitle("#PS-Description_HeaderObjectives");
		m_BriefingPage.SetShowForAnyFaction(true);
		m_BriefingPage.SetVisibleForEmptyFaction(true);
		m_BriefingPage.SetAutoObjectivesPage(true);
		m_BriefingPage.SetOrder(150);
		m_BriefingPage.RegisterToDescriptionManager();
	}
	
	/**
	 * @brief Assembles the objective rows of the generated briefing page for one viewer.
	 * @details Runs on the client when the page is opened: the roster is shared, but the rows a
	 * player sees depend on their faction, so the body cannot be replicated as one blob. A player
	 * with a faction gets their own plus the unassigned objectives; a faction-less viewer
	 * (spectator, solo) gets one headed block per faction present.
	 */
	string BuildBriefingMarkup(FactionKey factionKey)
	{
		if (factionKey != "")
			return GroupMarkup(factionKey, false, factionKey);
		
		array<FactionKey> groups = {};
		CollectBriefingGroups(groups);
		
		string text = "";
		foreach (FactionKey group : groups)
		{
			string block = GroupMarkup(group, true, "");
			if (block == "")
				continue;
			if (text != "")
				text += "<gap/>";
			text += block;
		}
		return text;
	}
	
	/**
	 * @brief Whether an objective belongs on the briefing page a given viewer sees.
	 * @details The per-objective visibility flags stay authoritative, so a mission that restricts an
	 * objective through m_aVisibleForFactions keeps that restriction on the generated page. A
	 * faction-less viewer sees the rows of the group being rendered, plus those shown to no faction.
	 */
	protected bool IsListedInBriefing(PS_Objective objective, FactionKey viewerKey, FactionKey groupKey)
	{
		if (!objective)
			return false;
		
		FactionKey owner = objective.GetFactionKey();
		if (viewerKey == "")
			return owner == groupKey && (objective.GetVisibleForFaction(groupKey) || objective.GetVisibleForEmptyFaction());
		
		return (owner == viewerKey || owner == "") && objective.GetVisibleForFaction(viewerKey);
	}
	
	/**
	 * @brief How many of the objectives a given viewer sees are already completed.
	 * @details Shares the listing predicate and the untitled-skip with GroupMarkup, so the folder
	 * counter can never disagree with the rows the viewer gets when the page is opened.
	 */
	void GetBriefingProgress(FactionKey factionKey, out int completed, out int total)
	{
		completed = 0;
		total = 0;
		if (factionKey != "")
		{
			CountListed(factionKey, factionKey, completed, total);
			return;
		}
		
		array<FactionKey> groups = {};
		CollectBriefingGroups(groups);
		foreach (FactionKey group : groups)
			CountListed("", group, completed, total);
	}
	
	protected void CollectBriefingGroups(notnull array<FactionKey> outGroups)
	{
		foreach (PS_Objective objective : m_aObjectives)
		{
			if (!objective)
				continue;
			FactionKey key = objective.GetFactionKey();
			if (outGroups.Contains(key) || !IsListedInBriefing(objective, "", key))
				continue;
			outGroups.Insert(key);
		}
	}
	
	protected void CountListed(FactionKey viewerKey, FactionKey groupKey, out int completed, out int total)
	{
		foreach (PS_Objective objective : m_aObjectives)
		{
			if (!IsListedInBriefing(objective, viewerKey, groupKey))
				continue;
			string title = objective.GetTitle();
			if (title == "")
				title = objective.GetName();
			if (title == "")
				continue;
			total++;
			if (objective.GetCompleted())
				completed++;
		}
	}
	
	protected string GroupMarkup(FactionKey groupKey, bool showHeader, FactionKey viewerKey)
	{
		string lines = "";
		foreach (PS_Objective objective : m_aObjectives)
		{
			if (!IsListedInBriefing(objective, viewerKey, groupKey))
				continue;
			
			string title = objective.GetTitle();
			if (title == "")
				title = objective.GetName();
			if (title == "")
				continue;
			
			string status;
			if (objective.GetCompleted())
				status = WidgetManager.Translate("#PS-MissionDescription_ObjectiveCompleted");
			else
				status = WidgetManager.Translate("#PS-MissionDescription_ObjectivePending");
			
			lines += string.Format("<b>%1</b> <color=150,150,150,255>%2</color><br/>", title, status);
		}
		
		if (lines == "")
			return "";
		if (showHeader && groupKey != "")
			lines = string.Format("<h>%1</h>", FactionDisplayName(groupKey)) + lines;
		return lines;
	}
	
	protected string FactionDisplayName(FactionKey key)
	{
		FactionManager factionManager = GetGame().GetFactionManager();
		if (factionManager)
		{
			Faction faction = factionManager.GetFactionByKey(key);
			if (faction)
				return faction.GetFactionName();
		}
		return key;
	}
	
	void GetObjectivesByFactionKey(FactionKey factionKey, out notnull array<PS_Objective> outObjectives)
	{
		foreach (PS_Objective objective : m_aObjectives)
		{
			if (objective.GetFactionKey() == factionKey)
				outObjectives.Insert(objective);
		}
	}
	
	PS_ObjectiveLevel GetFactionScoreLevel(FactionKey factionKey)
	{
		int score = 0;
		foreach (PS_Objective objective : m_aObjectives)
		{
			if (objective.GetFactionKey() == factionKey && objective.GetCompleted())
				score += objective.GetScore();
		}
		return GetObjectiveLevelByScore(score);
	}
	
	PS_ObjectiveLevel GetObjectiveLevelByScore(int score)
	{
		foreach (PS_ObjectiveLevel objectiveLevel : m_aObjectiveLavels)
		{
			if (objectiveLevel.GetScore() >= score)
				return objectiveLevel;
		}
		return m_aObjectiveLavels[m_aObjectiveLavels.Count() - 1];
	}
};

[BaseContainerProps(), BaseContainerCustomTitleField("m_sName")]
class PS_ObjectiveLevel
{
	[Attribute()]
	int m_iScore;
	[Attribute()]
	string m_sName;
	
	int GetScore()
	{
		return m_iScore;
	}
	
	string GetName()
	{
		return m_sName;
	}
}