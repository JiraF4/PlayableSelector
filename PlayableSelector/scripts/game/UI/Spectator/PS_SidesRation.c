class PS_SidesRation : SCR_ScriptedWidgetComponent
{	
	protected ResourceName m_sRatioLine = "{5DA4D8022F3FE19B}UI/Spectator/SideRatioLine.layout";
	
	ref map<FactionKey, PS_SidesRatioLine> m_RatioLines = new map<FactionKey, PS_SidesRatioLine>();

	protected bool m_bRatioVisible = true;
	
	override void HandlerAttached(Widget w)
	{
		super.HandlerAttached(w);
		
		if (!GetGame().InPlayMode())	
			return;
		
		PS_PlayableManager playableManager = PS_PlayableManager.GetInstance();
		if (playableManager)
			playableManager.m_eOnFactionChange.Insert(UpdateInfo);
		
		UpdateInfo(0, "", "");	
	}

	override void HandlerDeattached(Widget w)
	{
		PS_PlayableManager playableManager = PS_PlayableManager.GetInstance();
		if (playableManager)
			playableManager.m_eOnFactionChange.Remove(UpdateInfo);
		super.HandlerDeattached(w);
	}
	
	// Hides/shows the ratio bar itself: the layout widget and every line widget.
	// Line widgets are toggled individually because lines created later by
	// UpdateInfo must also start hidden while the ratio is off.
	void SetRatioVisible(bool visible)
	{
		m_bRatioVisible = visible;
		if (m_wRoot)
			m_wRoot.SetVisible(visible);
		foreach (FactionKey factionKey, PS_SidesRatioLine sidesRatioLine : m_RatioLines)
		{
			if (sidesRatioLine && sidesRatioLine.GetRootWidget())
				sidesRatioLine.GetRootWidget().SetVisible(visible);
		}
	}

	void UpdateInfo(int _playerId, FactionKey _factionKey, FactionKey _factionKeyOld)
	{
		PS_PlayableManager playableManager = PS_PlayableManager.GetInstance();
		
		map<FactionKey, int> factionsCount = new map<FactionKey, int>();
		
		map<RplId, ref PS_PlayableContainer> playables = playableManager.GetPlayables();
		foreach (RplId id, PS_PlayableContainer playableComponent : playables)
		{
			if (playableComponent.GetDamageState() == EDamageState.DESTROYED)
				continue;
			
			
			Faction faction = playableComponent.GetFaction();
			FactionKey factionKey = faction.GetFactionKey();
			if (factionsCount.Contains(factionKey))
				factionsCount[factionKey] = factionsCount[factionKey] + 1;
			else 
				factionsCount[factionKey] = 1;
		}
		
		array<FactionKey> toRemove = {};
		foreach (FactionKey factionKey, PS_SidesRatioLine sidesRatioLine : m_RatioLines)
		{
			if (!factionsCount.Contains(factionKey))
			{
				sidesRatioLine.GetRootWidget().RemoveFromHierarchy();
				toRemove.Insert(factionKey);
			}
		}
		foreach (FactionKey factionKey : toRemove)
			m_RatioLines.Remove(factionKey);
		
		foreach (FactionKey factionKey, int count : factionsCount)
		{
			if (!m_RatioLines.Contains(factionKey))
			{
				Widget lineWidget = GetGame().GetWorkspace().CreateWidgets(m_sRatioLine, m_wRoot);
				PS_SidesRatioLine sidesRatioLine = PS_SidesRatioLine.Cast(lineWidget.FindHandler(PS_SidesRatioLine));
				sidesRatioLine.SetFaction(factionKey);
				sidesRatioLine.SetCount(count);
				m_RatioLines[factionKey] = sidesRatioLine;
			}
			else
				m_RatioLines[factionKey].SetCount(count);
		}

		foreach (FactionKey factionKey, PS_SidesRatioLine sidesRatioLine : m_RatioLines)
		{
			if (sidesRatioLine && sidesRatioLine.GetRootWidget())
				sidesRatioLine.GetRootWidget().SetVisible(m_bRatioVisible);
		}
	}
}