class PS_MissionDescriptionEditableUI : ScriptedWidgetComponent
{
	Widget m_wRoot;
	
	protected PS_MissionDescription m_rMissionDescription;
	protected ref PS_RichTextFlowRenderer m_RichTextRenderer;
	
	RichTextWidget m_wRichTextEditable;
	
	override void HandlerAttached(Widget w)
	{
		super.HandlerAttached(w);
		m_wRoot = w;
		
		m_wRichTextEditable = RichTextWidget.Cast(w.FindAnyWidget("RichTextEditable"));
		
		GetGame().GetCallqueue().CallLater(GetDescription, 0);
	}

	override void HandlerDeattached(Widget w)
	{
		GetGame().GetCallqueue().Remove(GetDescription);
		if (m_RichTextRenderer)
			m_RichTextRenderer.Clear();
		m_RichTextRenderer = null;
		super.HandlerDeattached(w);
	}

	void GetDescription()
	{
		PS_MissionDescriptionContentUI currentHandlerContent = PS_MissionDescriptionContentUI.Cast(m_wRoot.FindHandler(PS_MissionDescriptionContentUI));
		if (!currentHandlerContent)
			return;

		m_rMissionDescription = currentHandlerContent.GetMissionDescription();
		UpdateDescription();
	}
	
	void UpdateDescription()
	{
		if (!m_wRichTextEditable || !m_rMissionDescription)
			return;

		string description = GetDescriptionText();
		if (m_RichTextRenderer)
		{
			m_RichTextRenderer.Clear();
			m_RichTextRenderer = null;
		}

		if (!description.Contains("<link=") && !description.Contains("<h>") && !description.Contains("<b>") && !description.Contains("<color=") && !description.Contains("<br>") && !description.Contains("<br/>") && !description.Contains("<hr") && !description.Contains("<gap") && !description.Contains("<image="))
		{
			m_wRichTextEditable.SetVisible(true);
			m_wRichTextEditable.SetText(PS_RichTextFlowRenderer.StripUnknownTags(description));
			return;
		}

		Widget scroll = m_wRichTextEditable.GetParent();
		if (!scroll)
			return;

		m_wRichTextEditable.RemoveFromHierarchy();
		m_wRichTextEditable = null;

		scroll.SetFlags(WidgetFlags.CLIPCHILDREN);
		m_RichTextRenderer = PS_RichTextFlowRenderer.Render(scroll, description, 430);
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
