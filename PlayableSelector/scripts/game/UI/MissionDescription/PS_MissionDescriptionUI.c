class PS_MissionDescriptionUI : ScriptedWidgetComponent
{
	protected ResourceName m_rStartLayout = "{B965F43FBD01E4B5}UI/MissionDescription/MissionDescriptionListScroll.layout";
	
	protected Widget m_wRoot;
	protected FrameWidget m_wContentFrame;
	protected Widget m_wCurrentContent;
	protected ImageWidget m_wFolderIcon;
	protected ButtonWidget m_wMissionDescriptionHeaderButton;
	protected ButtonWidget m_wNavigationSwitchMissionDescription;
	protected TextWidget m_wMissionDescriptionHeaderText;
	
	protected SCR_InputButtonComponent m_hNavigationSwitchMissionDescription;
	protected SCR_ButtonBaseComponent m_hMissionDescriptionHeaderButton;
	protected PS_MissionDescription m_rPreviousMapDescription;
	protected PS_MissionDescription m_rCurrentMapDescription;
	protected Widget m_wCachedUniformsContent;
	protected PS_MissionDescription m_CachedUniformsDescription;
	protected FactionKey m_CachedUniformsFaction;
	
	// -------------------- Handler events --------------------
	override void HandlerAttached(Widget w)
	{
		m_wRoot = w;
		m_wContentFrame = FrameWidget.Cast(w.FindAnyWidget("ContentFrame"));
		m_wMissionDescriptionHeaderButton = ButtonWidget.Cast(w.FindAnyWidget("MissionDescriptionHeaderButton"));
		m_wNavigationSwitchMissionDescription = ButtonWidget.Cast(w.FindAnyWidget("NavigationSwitchMissionDescription"));
		m_wMissionDescriptionHeaderText = TextWidget.Cast(w.FindAnyWidget("MissionDescriptionHeaderText"));
		m_wFolderIcon = ImageWidget.Cast(w.FindAnyWidget("FolderIcon"));
		
		m_hNavigationSwitchMissionDescription = SCR_InputButtonComponent.Cast(m_wNavigationSwitchMissionDescription.FindHandler(SCR_InputButtonComponent));		
		if (!GetGame().InPlayMode())
			return;
		OpenDescriptionList();
		GetGame().GetCallqueue().CallLater(AddOnClick, 0);
		
		m_hNavigationSwitchMissionDescription.m_OnClicked.Insert(Action_SwitchMissionDescription);
		GetGame().GetInputManager().AddActionListener("SwitchMissionDescription", EActionTrigger.DOWN, Action_SwitchMissionDescription);
	}

	override void HandlerDeattached(Widget w)
	{
		if (GetGame().InPlayMode())
		{
			GetGame().GetCallqueue().Remove(AddOnClick);
			InputManager inputManager = GetGame().GetInputManager();
			if (inputManager)
				inputManager.RemoveActionListener("SwitchMissionDescription", EActionTrigger.DOWN, Action_SwitchMissionDescription);
		}
		if (m_hNavigationSwitchMissionDescription)
			m_hNavigationSwitchMissionDescription.m_OnClicked.Remove(Action_SwitchMissionDescription);
		if (m_hMissionDescriptionHeaderButton)
			m_hMissionDescriptionHeaderButton.m_OnClicked.Remove(MissionDescriptionHeaderButtonClicked);
		m_wCachedUniformsContent = null;
		m_CachedUniformsDescription = null;
		m_wCurrentContent = null;
		super.HandlerDeattached(w);
	}
	
	void AddOnClick()
	{
		m_hMissionDescriptionHeaderButton = SCR_ButtonBaseComponent.Cast(m_wMissionDescriptionHeaderButton.FindHandler(SCR_ButtonBaseComponent));
		if (m_hMissionDescriptionHeaderButton)
			m_hMissionDescriptionHeaderButton.m_OnClicked.Insert(MissionDescriptionHeaderButtonClicked);
	}

	protected FactionKey GetLocalViewerFactionKey()
	{
		PS_PlayableManager playableManager = PS_PlayableManager.GetInstance();
		PlayerController pc = GetGame().GetPlayerController();
		if (!playableManager || !pc)
			return "";

		return playableManager.GetPlayerFactionKey(pc.GetPlayerId());
	}
	
	void RemoveCurrentContent(PS_MissionDescription mapDescription)
	{
		if (m_wCurrentContent)
		{
			if (m_wCurrentContent == m_wCachedUniformsContent)
				m_wCachedUniformsContent.SetVisible(false);
			else
				m_wContentFrame.RemoveChild(m_wCurrentContent);
			m_wCurrentContent = null;
			m_rPreviousMapDescription = mapDescription;
			m_wFolderIcon.SetVisible(true);
		}
	}
	
	void OpenDescriptionList()
	{
		RemoveCurrentContent(null);
		m_wFolderIcon.SetVisible(false);
		
		m_wCurrentContent = GetGame().GetWorkspace().CreateWidgets(m_rStartLayout);
		PS_MissionDescriptionContentUI handler = PS_MissionDescriptionContentUI.Cast(m_wCurrentContent.FindHandler(PS_MissionDescriptionContentUI));
		handler.SetMissionUI(this);
		m_wMissionDescriptionHeaderText.SetText("#PS-MissionDescription_Header");
		m_wContentFrame.AddChild(m_wCurrentContent);
	}
	
	void SwitchContent(PS_MissionDescription mapDescription)
	{
		RemoveCurrentContent(mapDescription);
		
		m_rCurrentMapDescription = mapDescription;

		bool isUniforms = mapDescription && mapDescription.IsAutoUniformsPage();
		FactionKey viewerFaction = "";
		if (isUniforms)
		{
			viewerFaction = GetLocalViewerFactionKey();
			if (m_wCachedUniformsContent && m_CachedUniformsDescription == mapDescription && m_CachedUniformsFaction == viewerFaction)
			{
				m_wCurrentContent = m_wCachedUniformsContent;
				m_wCurrentContent.SetVisible(true);
				PS_MissionDescriptionContentUI cachedHandler = PS_MissionDescriptionContentUI.Cast(m_wCurrentContent.FindHandler(PS_MissionDescriptionContentUI));
				if (cachedHandler)
					m_wMissionDescriptionHeaderText.SetText(cachedHandler.GetTitle());
				return;
			}

			if (m_wCachedUniformsContent)
			{
				m_wContentFrame.RemoveChild(m_wCachedUniformsContent);
				m_wCachedUniformsContent = null;
				m_CachedUniformsDescription = null;
			}
		}

		m_wCurrentContent = GetGame().GetWorkspace().CreateWidgets(mapDescription.GetDescriptionLayout());
		
		PS_MissionDescriptionContentUI handler = PS_MissionDescriptionContentUI.Cast(m_wCurrentContent.FindHandler(PS_MissionDescriptionContentUI));
		handler.SetMissionUI(this);
		handler.SetMissionDescription(mapDescription);
		m_wMissionDescriptionHeaderText.SetText(handler.GetTitle());
		m_wContentFrame.AddChild(m_wCurrentContent);

		if (isUniforms)
		{
			m_wCachedUniformsContent = m_wCurrentContent;
			m_CachedUniformsDescription = mapDescription;
			m_CachedUniformsFaction = viewerFaction;
		}
	}
	
	void Action_SwitchMissionDescription()
	{
		m_wRoot.SetVisible(!m_wRoot.IsVisible());
	}
	
	void SwitchBack()
	{
		OpenDescriptionList();
		
		/*
		if (!m_rPreviousMapDescription) {
			OpenDescriptionList();
			return;
		}
		
		RemoveCurrentContent(null);
		
		m_wContentFrame.RemoveChild(m_wCurrentContent);
		m_rCurrentLayout = m_rPreviousLayout;
		m_wCurrentContent = GetGame().GetWorkspace().CreateWidgets(m_rCurrentLayout);
		m_rPreviousLayout = "";
		
		PS_MissionDescriptionContentUI handler = PS_MissionDescriptionContentUI.Cast(m_wCurrentContent.FindHandler(PS_MissionDescriptionContentUI));
		handler.SetMissionUI(this);
		m_wMissionDescriptionHeaderText.SetText(handler.GetTitle());
		m_wContentFrame.AddChild(m_wCurrentContent);
		m_wFolderIcon.SetVisible(false);
		*/
	}
	
	
	// -------------------- Buttons events --------------------
	void MissionDescriptionHeaderButtonClicked(SCR_ButtonBaseComponent headerButton)
	{
		SwitchBack();
	}
}