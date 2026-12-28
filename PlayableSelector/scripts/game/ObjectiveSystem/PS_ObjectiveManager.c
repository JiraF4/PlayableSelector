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
	 * (spectator, solo) gets one block per faction present. Both are filed under the same
	 * heading-plus-progress header, so the page never changes shape with the viewer.
	 */
	string BuildBriefingMarkup(FactionKey factionKey)
	{
		int completed;
		int total;
		if (factionKey != "")
		{
			string own = GroupMarkup(factionKey, factionKey, completed, total);
			if (own == "")
				return "";
			return GroupHeaderMarkup(factionKey, completed, total) + own;
		}
		
		array<FactionKey> groups = {};
		CollectBriefingGroups(groups);
		
		string text = "";
		foreach (FactionKey group : groups)
		{
			string block = GroupMarkup(group, "", completed, total);
			if (block == "")
				continue;
			if (text != "")
				text += "<gap/>";
			text += GroupHeaderMarkup(group, completed, total) + block;
		}
		return text;
	}
	
	/**
	 * @brief The "completed x/y" line under a group heading.
	 * @details Progress is reported inside the page rather than on the folder row: the row is built
	 * once per briefing open and shared by every faction, so a counter there would go stale.
	 */
	protected string ProgressMarkup(int completed, int total)
	{
		return string.Format(
			"<color=150,150,150,255>%1 %2/%3</color><br/><gap/>",
			WidgetManager.Translate("#PS-MissionDescription_ObjectiveCompleted"),
			completed,
			total
		);
	}
	
	/**
	 * @brief The heading a group of objective cards is filed under, with its progress line.
	 * @details Objectives that carry no faction key have no name to show, so their block opens
	 * straight on the progress line instead of an empty heading.
	 */
	protected string GroupHeaderMarkup(FactionKey groupKey, int completed, int total)
	{
		if (groupKey == "")
			return ProgressMarkup(completed, total);
		
		return "<h>" + FactionDisplayName(groupKey) + "</h>" + ProgressMarkup(completed, total);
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
	
	protected string GroupMarkup(FactionKey groupKey, FactionKey viewerKey, out int completed, out int total)
	{
		completed = 0;
		total = 0;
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
			{
				completed++;
				status = WidgetManager.Translate("#PS-MissionDescription_ObjectiveCompleted");
			}
			else
				status = WidgetManager.Translate("#PS-MissionDescription_ObjectivePending");
			
			total++;
			
			// One card per objective: the name owns the first line, so a long title can never run
			// into the state word, and the authored text gets a third line of its own.
			if (lines != "")
				lines += "<gap/>";
			
			lines += "<b>" + title + "</b><br/><color=150,150,150,255>" + status + "</color>";
			
			string text = objective.GetTextData();
			if (text == "")
				continue;
			int len = text.Length();
			if (len >= 5 && text.Substring(len - 5, 5) == "<br/>")
				text = text.Substring(0, len - 5);
			lines += "<br/><color=150,150,150,255>— " + text + "</color>";
		}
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
		int completedScore = 0;
		int maxScore = 0;
		foreach (PS_Objective objective : m_aObjectives)
		{
			if (objective.GetFactionKey() != factionKey)
				continue;

			int objectiveScore = objective.GetScore();
			maxScore += objectiveScore;
			if (objective.GetCompleted())
				completedScore += objectiveScore;
		}

		int normalizedScore = 0;
		if (maxScore > 0)
			normalizedScore = Math.Round((completedScore * 100.0) / maxScore);

		return GetObjectiveLevelByScore(normalizedScore);
	}
	
	PS_ObjectiveLevel GetObjectiveLevelByScore(int score)
	{
		if (!m_aObjectiveLavels || m_aObjectiveLavels.IsEmpty())
			return null;

		PS_ObjectiveLevel bestLevel = m_aObjectiveLavels[0];
		foreach (PS_ObjectiveLevel objectiveLevel : m_aObjectiveLavels)
		{
			if (objectiveLevel.GetScore() <= score && objectiveLevel.GetScore() >= bestLevel.GetScore())
				bestLevel = objectiveLevel;
		}
		return bestLevel;
	}

	static string GetObjectivePersistenceKey(notnull PS_Objective objective, int fallbackIndex = 0)
	{
		string entityName = objective.GetName();
		if (entityName != "")
			return "name:" + entityName;

		return string.Format("meta:%1|%2|%3", objective.GetFactionKey(), objective.GetTitle(), fallbackIndex);
	}

	void CaptureStates_S(notnull map<string, bool> outStates)
	{
		if (!Replication.IsServer())
			return;

		outStates.Clear();
		for (int i = 0; i < m_aObjectives.Count(); i++)
		{
			PS_Objective objective = m_aObjectives[i];
			if (!objective)
				continue;

			outStates.Set(GetObjectivePersistenceKey(objective, i), objective.GetCompleted());
		}
	}

	void RestoreStates_S(notnull map<string, bool> states)
	{
		if (!Replication.IsServer())
			return;

		for (int i = 0; i < m_aObjectives.Count(); i++)
		{
			PS_Objective objective = m_aObjectives[i];
			if (!objective)
				continue;

			string key = GetObjectivePersistenceKey(objective, i);
			bool completed;
			if (!states.Find(key, completed))
				continue;

			objective.SetCompletedSilent_S(completed);
		}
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