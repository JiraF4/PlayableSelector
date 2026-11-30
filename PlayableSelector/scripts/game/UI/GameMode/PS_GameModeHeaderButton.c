class PS_GameModeHeaderButton : SCR_ButtonBaseComponent
{
	[Attribute("0", UIWidgets.ComboBox, "Game state", enums: ParamEnumArray.FromEnum(SCR_EGameModeState))]
	SCR_EGameModeState m_eState;
	
	TextWidget m_wStateText;
	TextWidget m_wStageTimerText;
	
	ImageWidget m_wActiveImage;
	protected ResourceName m_sImageSet = "{D17288006833490F}UI/Textures/Icons/icons_wrapperUI-32.imageset";
	
	override void HandlerAttached(Widget w)
	{
		super.HandlerAttached(w);
		m_wActiveImage = ImageWidget.Cast(w.FindAnyWidget("ActiveImage"));
		m_wStateText = TextWidget.Cast(w.FindAnyWidget("StateText"));
		m_wStageTimerText = TextWidget.Cast(w.FindAnyWidget("StageTimerText"));
		if (m_wStageTimerText)
		{
			GetGame().GetCallqueue().CallLater(UpdateStageTimerDisplay, 250, true);
			UpdateStageTimerDisplay();
		}
	}

	override void HandlerDeattached(Widget w)
	{
		if (GetGame() && GetGame().GetCallqueue())
			GetGame().GetCallqueue().Remove(UpdateStageTimerDisplay);
		super.HandlerDeattached(w);
	}
	
	void SetStateAvailable(bool avaliable)
	{
		SetToggleable(true);
		if (avaliable)
			m_wStateText.SetColor(Color.White);
		else
			m_wStateText.SetColor(Color.Gray);
	}
	
	void Update()
	{
		PS_GameModeCoop gameMode = PS_GameModeCoop.Cast(GetGame().GetGameMode());
		
		if (m_eState == gameMode.GetState()) 
		{
			SetStateAvailable(true);
			if (m_wActiveImage)
				m_wActiveImage.SetVisible(!m_wStageTimerText || !m_wStageTimerText.IsVisible());
		}
		
		if (PS_PlayersHelper.IsAdminOrServer())
			SetStateAvailable(true);
		
		// TODO: fix me please
		if (m_eState == SCR_EGameModeState.BRIEFING && gameMode.GetState() == SCR_EGameModeState.SLOTSELECTION) SetStateAvailable(true);
		if (m_eState == SCR_EGameModeState.SLOTSELECTION && gameMode.GetState() == SCR_EGameModeState.BRIEFING) SetStateAvailable(true);
		
		PlayerController playerController = GetGame().GetPlayerController();
		PS_PlayableControllerComponent playableController = PS_PlayableControllerComponent.Cast(playerController.FindComponent(PS_PlayableControllerComponent));
		bool toggle = m_eState == playableController.GetMenuState();
		if (IsToggled() != toggle) SetToggled(toggle);

		UpdateStageTimerDisplay();
	}

	void UpdateStageTimerDisplay()
	{
		if (!m_wStageTimerText)
			return;

		PS_GameModeCoop gameMode = PS_GameModeCoop.Cast(GetGame().GetGameMode());
		PS_StageTimerManager stageTimer = PS_StageTimerManager.GetInstance();
		bool showCountdown = gameMode && stageTimer && !stageTimer.IsExternallyManaged() && stageTimer.IsTimerEnabled() && stageTimer.IsTimerActive() && m_eState == gameMode.GetState();
		bool showElapsed = !showCountdown && gameMode && stageTimer && stageTimer.HasStageStarted() && m_eState == gameMode.GetState();

		if (!showCountdown && !showElapsed)
		{
			m_wStageTimerText.SetVisible(false);
			if (m_wStateText)
				OverlaySlot.SetPadding(m_wStateText, 8, 8, 12, 8);
			if (m_wActiveImage && gameMode && m_eState == gameMode.GetState())
				m_wActiveImage.SetVisible(true);
			return;
		}

		if (m_wStateText)
			OverlaySlot.SetPadding(m_wStateText, 8, 8, 56, 8);

		int totalSeconds;
		if (showCountdown)
			totalSeconds = Math.Ceil(stageTimer.GetRemainingSeconds());
		else
			totalSeconds = Math.Floor(stageTimer.GetElapsedSeconds());

		if (totalSeconds < 0)
			totalSeconds = 0;

		int hours = totalSeconds / 3600;
		int remAfterHours = totalSeconds - hours * 3600;
		int minutes = remAfterHours / 60;
		int seconds = remAfterHours - minutes * 60;

		if (hours > 0)
			m_wStageTimerText.SetTextFormat("%1:%2:%3", hours.ToString(2), minutes.ToString(2), seconds.ToString(2));
		else
			m_wStageTimerText.SetTextFormat("%1:%2", minutes.ToString(2), seconds.ToString(2));

		m_wStageTimerText.SetColor(Color.White);
		if (showCountdown && (stageTimer.IsPaused() || stageTimer.IsWaitingPlayers()))
			m_wStageTimerText.SetOpacity(0.8);
		else
			m_wStageTimerText.SetOpacity(1.0);

		m_wStageTimerText.SetVisible(true);
		if (m_wActiveImage)
			m_wActiveImage.SetVisible(false);
	}
}