class PS_MissionDescriptionEditableUI : ScriptedWidgetComponent
{
	Widget m_wRoot;
	
	protected PS_MissionDescription m_rMissionDescription;
	protected ref PS_RichTextFlowRenderer m_RichTextRenderer;
	protected ScrollLayoutWidget m_wScroll;
	protected string m_sLastDescription;
	protected bool m_bHasRendered;
	protected bool m_bSubscribedToRoster;
	
	RichTextWidget m_wRichTextEditable;
	
	override void HandlerAttached(Widget w)
	{
		super.HandlerAttached(w);
		m_wRoot = w;
		
		m_wRichTextEditable = RichTextWidget.Cast(w.FindAnyWidget("RichTextEditable"));
		m_wScroll = ScrollLayoutWidget.Cast(w.FindAnyWidget("ScrollLayout0"));
		if (!m_wScroll && m_wRichTextEditable)
			m_wScroll = ScrollLayoutWidget.Cast(m_wRichTextEditable.GetParent());
		
		GetGame().GetCallqueue().CallLater(GetDescription, 0);
	}

	override void HandlerDeattached(Widget w)
	{
		if (GetGame() && GetGame().GetCallqueue())
		{
			GetGame().GetCallqueue().Remove(GetDescription);
			GetGame().GetCallqueue().Remove(RefreshAutoPage);
		}
		UnsubscribeFromRosterEvents();
		if (m_RichTextRenderer)
			m_RichTextRenderer.Clear();
		m_RichTextRenderer = null;
		m_wScroll = null;
		super.HandlerDeattached(w);
	}

	void GetDescription()
	{
		PS_MissionDescriptionContentUI currentHandlerContent = PS_MissionDescriptionContentUI.Cast(m_wRoot.FindHandler(PS_MissionDescriptionContentUI));
		if (!currentHandlerContent)
			return;

		m_rMissionDescription = currentHandlerContent.GetMissionDescription();
		if (m_rMissionDescription && (m_rMissionDescription.IsAutoSquadRosterPage() || m_rMissionDescription.IsAutoObjectivesPage()))
			SubscribeToRosterEvents();
		UpdateDescription();
	}
	
	void UpdateDescription()
	{
		if (!m_rMissionDescription)
			return;
		if (!m_wRichTextEditable && !m_wScroll)
			return;

		string description = GetDescriptionText();
		m_sLastDescription = description;
		m_bHasRendered = true;

		float restoreScrollY = -1;
		if (m_wScroll && m_RichTextRenderer)
		{
			float sx;
			m_wScroll.GetSliderPosPixels(sx, restoreScrollY);
		}

		if (m_RichTextRenderer)
		{
			m_RichTextRenderer.Clear();
			m_RichTextRenderer = null;
		}

		if (m_wRichTextEditable && !description.Contains("<link=") && !description.Contains("<h>") && !description.Contains("<b>") && !description.Contains("<color=") && !description.Contains("<br>") && !description.Contains("<br/>") && !description.Contains("<hr") && !description.Contains("<gap") && !description.Contains("<image="))
		{
			m_wRichTextEditable.SetVisible(true);
			m_wRichTextEditable.SetText(PS_RichTextFlowRenderer.StripUnknownTags(description));
			return;
		}

		Widget scroll = m_wScroll;
		if (!scroll && m_wRichTextEditable)
			scroll = m_wRichTextEditable.GetParent();
		if (!scroll)
			return;

		if (m_wRichTextEditable)
		{
			m_wRichTextEditable.RemoveFromHierarchy();
			m_wRichTextEditable = null;
		}

		scroll.SetFlags(WidgetFlags.CLIPCHILDREN);
		m_RichTextRenderer = PS_RichTextFlowRenderer.Render(scroll, description, 430, restoreScrollY);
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
		playableManager.GetOnPlayerPlayableChange().Insert(OnRosterPlayerSlotChanged);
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
		playableManager.GetOnPlayerPlayableChange().Remove(OnRosterPlayerSlotChanged);
		playableManager.GetOnFactionChange().Remove(OnRosterFactionChanged);
	}

	protected void OnRosterPlayableChanged(RplId id, PS_PlayableContainer playableComponent)
	{
		ScheduleRefreshAutoPage();
	}

	protected void OnRosterGroupChanged(RplId id, PS_PlayableContainer playableComponent, SCR_AIGroup aiGroup)
	{
		ScheduleRefreshAutoPage();
	}

	protected void OnRosterPlayerSlotChanged(int playerId, RplId playableId)
	{
		ScheduleRefreshAutoPage();
	}

	protected void OnRosterFactionChanged(int playerId, FactionKey factionKey, FactionKey factionKeyOld)
	{
		ScheduleRefreshAutoPage();
	}

	protected void ScheduleRefreshAutoPage()
	{
		if (!GetGame() || !GetGame().GetCallqueue())
			return;
		GetGame().GetCallqueue().Remove(RefreshAutoPage);
		GetGame().GetCallqueue().CallLater(RefreshAutoPage, 150, false);
	}

	void RefreshAutoPage()
	{
		if (!m_rMissionDescription)
			return;
		if (!m_rMissionDescription.IsAutoSquadRosterPage() && !m_rMissionDescription.IsAutoObjectivesPage())
			return;

		string description = GetDescriptionText();
		if (m_bHasRendered && description == m_sLastDescription)
			return;

		UpdateDescription();
	}
	
	// The generated Objectives/Roster pages cannot ship replicated text: one blob would carry another
	// player's faction and language, so they are assembled here on the client.
	protected string GetDescriptionText()
	{
		if (m_rMissionDescription.IsAutoSquadRosterPage())
		{
			PS_SpawnMarkersComponent spawnMarkers = PS_SpawnMarkersComponent.GetInstance();
			if (!spawnMarkers)
				return "";
			return spawnMarkers.BuildBriefingRosterMarkup(GetLocalFactionKey());
		}

		if (!m_rMissionDescription.IsAutoObjectivesPage())
			return m_rMissionDescription.GetTextData();
		
		PS_ObjectiveManager objectiveManager = PS_ObjectiveManager.GetInstance();
		if (!objectiveManager)
			return "";
		
		return objectiveManager.BuildBriefingMarkup(GetLocalFactionKey());
	}
	
	protected FactionKey GetLocalFactionKey()
	{
		PS_PlayableManager playableManager = PS_PlayableManager.GetInstance();
		PlayerController playerController = GetGame().GetPlayerController();
		if (!playableManager || !playerController)
			return "";
		
		return playableManager.GetPlayerFactionKey(playerController.GetPlayerId());
	}
}
