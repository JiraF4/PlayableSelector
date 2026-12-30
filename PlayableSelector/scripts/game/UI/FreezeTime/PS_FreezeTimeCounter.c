class PS_FreezeTimeCounter : SCR_ScriptedWidgetComponent
{
	protected TextWidget m_wFreezeTimeCounterText;
	protected TextWidget m_wFreezeTimeText;
	protected SizeLayoutWidget m_wSizeLayout;
	protected VerticalLayoutWidget m_wVerticalLayout;
	
	protected ImageWidget m_wFill;
	protected ImageWidget m_wEmpty;

	protected float m_fSmoothRemaining = -1.0;
	protected float m_fLastServerRemaining = -1.0;
	protected int m_iLastDisplayedSecond = -1;
	protected bool m_bLastHardFreeze = false;
	protected bool m_bLastResumeHoldLayout = false;
	protected PS_EFreezePhase m_eLastFreezePhase = PS_EFreezePhase.NOT_STARTED;
	protected string m_sLastTitleText = "";
	protected string m_sLastHoldBodyText = "";
	protected int m_iLastHoldReturned = -1;
	protected int m_iLastHoldTotal = -1;
	protected float m_fLastHoldHeight = -1.0;
	protected ref Color m_ColorOrange;
	protected ref Color m_ColorHoldText;

	override void HandlerAttached(Widget w)
	{
		super.HandlerAttached(w);
		m_wRoot = w;
		m_wFreezeTimeCounterText = TextWidget.Cast(w.FindAnyWidget("FreezeTimeCounterText"));
		m_wFreezeTimeText = TextWidget.Cast(w.FindAnyWidget("FreezeTimeText"));
		m_wSizeLayout = SizeLayoutWidget.Cast(w.FindAnyWidget("SizeLayout0"));
		m_wVerticalLayout = VerticalLayoutWidget.Cast(w.FindAnyWidget("VerticalLayout0"));
		
		m_wEmpty = ImageWidget.Cast(w.FindAnyWidget("Fill"));
		m_wFill = ImageWidget.Cast(w.FindAnyWidget("Empty"));

		m_ColorOrange = new Color(0.760998, 0.386007, 0.078004, 1.000000);
		m_ColorHoldText = new Color(0.85, 0.85, 0.85, 1.0);
		ResetSmoothState();

		UpdateDisplay();
		GetGame().GetCallqueue().CallLater(UpdateDisplay, 0, true);
	}

	override void HandlerDeattached(Widget w)
	{
		super.HandlerDeattached(w);
		GetGame().GetCallqueue().Remove(UpdateDisplay);

		PS_FreezeManager freezeManager = PS_FreezeManager.GetInstance();
		if (freezeManager)
			freezeManager.ClearHUDReference();
	}

	protected void ResetSmoothState()
	{
		m_fSmoothRemaining = -1.0;
		m_fLastServerRemaining = -1.0;
		m_iLastDisplayedSecond = -1;
		m_bLastHardFreeze = false;
		m_bLastResumeHoldLayout = false;
		m_eLastFreezePhase = PS_EFreezePhase.NOT_STARTED;
		m_sLastTitleText = "";
		m_sLastHoldBodyText = "";
		m_iLastHoldReturned = -1;
		m_iLastHoldTotal = -1;
		m_fLastHoldHeight = -1.0;
	}

	protected void ApplyLayoutMode(bool resumeHold)
	{
		if (m_bLastResumeHoldLayout == resumeHold)
			return;
		m_bLastResumeHoldLayout = resumeHold;

		if (resumeHold)
		{
			if (m_wSizeLayout)
			{
				m_wSizeLayout.EnableWidthOverride(true);
				m_wSizeLayout.SetWidthOverride(720);
				// Start with roomy height so wrapped text is never clipped before FitResumeHoldHeight measures it.
				m_wSizeLayout.EnableHeightOverride(true);
				m_fLastHoldHeight = 180.0;
				m_wSizeLayout.SetHeightOverride(m_fLastHoldHeight);
			}
			if (m_wVerticalLayout)
				AlignableSlot.SetPadding(m_wVerticalLayout, 24, 14, 24, 14);
			if (m_wFreezeTimeCounterText)
			{
				m_wFreezeTimeCounterText.SetExactFontSize(22);
				m_wFreezeTimeCounterText.SetTextWrapping(true);
				m_wFreezeTimeCounterText.SetOutline(2, 0xFF000000);
				AlignableSlot.SetHorizontalAlign(m_wFreezeTimeCounterText, LayoutHorizontalAlign.Stretch);
			}
		}
		else
		{
			if (m_wSizeLayout)
			{
				m_wSizeLayout.EnableWidthOverride(true);
				m_wSizeLayout.SetWidthOverride(240);
				m_wSizeLayout.EnableHeightOverride(true);
				m_fLastHoldHeight = -1.0;
				m_wSizeLayout.SetHeightOverride(114);
			}
			if (m_wVerticalLayout)
				AlignableSlot.SetPadding(m_wVerticalLayout, 30, 10, 30, 10);
			if (m_wFreezeTimeCounterText)
			{
				m_wFreezeTimeCounterText.SetExactFontSize(48);
				m_wFreezeTimeCounterText.SetTextWrapping(false);
				m_wFreezeTimeCounterText.SetOutline(0);
				AlignableSlot.SetHorizontalAlign(m_wFreezeTimeCounterText, LayoutHorizontalAlign.Center);
			}
		}
	}

	// Measured via GetScreenSize + DPIUnscale (like LL_HardFreezeHud.FitBanner) because
	// Enfusion SizeToContent does not reliably expand upward around wrapped TextWidgets.
	protected void FitResumeHoldHeight()
	{
		if (!m_wSizeLayout || !GetGame() || !GetGame().GetWorkspace())
			return;

		float w, titleH, bodyH;
		if (m_wFreezeTimeText)
			m_wFreezeTimeText.GetScreenSize(w, titleH);
		if (m_wFreezeTimeCounterText)
			m_wFreezeTimeCounterText.GetScreenSize(w, bodyH);

		float contentH = GetGame().GetWorkspace().DPIUnscale(titleH + bodyH);
		if (contentH <= 0)
			return;

		// VerticalLayout0 padding (14 + 14) + FreezeTimeText bottom padding (6) + 4px breathing room.
		float targetH = Math.Max(114.0, contentH + 38.0);
		if (Math.AbsFloat(targetH - m_fLastHoldHeight) < 1.0)
			return;

		m_fLastHoldHeight = targetH;
		m_wSizeLayout.SetHeightOverride(targetH);
	}
	
	protected void UpdateDisplay()
	{
		PS_FreezeManager freezeManager = PS_FreezeManager.GetInstance();
		if (!freezeManager || !m_wRoot)
			return;

		if (!freezeManager.IsHardFreezeActive() && freezeManager.IsFreezeTimeEnd())
		{
			m_wRoot.RemoveFromHierarchy();
			return;
		}

		bool isHardFreeze = freezeManager.IsHardFreezeActive();
		PS_EFreezePhase phase = freezeManager.GetFreezePhase();
		bool wasResumeHold = m_bLastResumeHoldLayout;

		if (isHardFreeze)
		{
			float remSec = freezeManager.GetHardFreezeRemaining();
			float durSec = freezeManager.GetHardFreezeDuration();

			if (remSec < 0)
			{
				ApplyLayoutMode(true);
				if (!wasResumeHold || !m_bLastHardFreeze || m_eLastFreezePhase != phase)
				{
					m_bLastHardFreeze = true;
					m_eLastFreezePhase = phase;
					m_sLastHoldBodyText = "";
					m_iLastHoldReturned = -1;
					m_iLastHoldTotal = -1;
					if (m_wFreezeTimeCounterText)
						m_wFreezeTimeCounterText.SetColor(m_ColorHoldText);
					if (m_wEmpty)
						m_wEmpty.SetColor(Color.Red);
				}

				m_fSmoothRemaining = -1.0;
				m_fLastServerRemaining = -1.0;
				m_iLastDisplayedSecond = -1;

				if (m_sLastTitleText != "#PS-Resume_HoldTitle")
				{
					m_sLastTitleText = "#PS-Resume_HoldTitle";
					if (m_wFreezeTimeText)
						m_wFreezeTimeText.SetText("#PS-Resume_HoldTitle");
				}

				float snapSec = 0;
				PS_GameModeCoop gm = PS_GameModeCoop.Cast(GetGame().GetGameMode());
				if (gm)
					snapSec = gm.GetResumedSnapshotTime();
				int totalSnapSec = Math.Floor(snapSec);
				if (totalSnapSec < 0)
					totalSnapSec = 0;
				int snapH = totalSnapSec / 3600;
				int snapM = (totalSnapSec - snapH * 3600) / 60;
				int snapS = totalSnapSec - snapH * 3600 - snapM * 60;
				string snapTimeStr = string.Format("%1:%2:%3", snapH.ToString(2), snapM.ToString(2), snapS.ToString(2));

				int returnedCount = 0;
				int totalCount = 0;
				PS_PlayableManager pm = PS_PlayableManager.GetInstance();
				if (pm)
					pm.GetResumeReturnProgress(returnedCount, totalCount);

				string bodyText = WidgetManager.Translate("#PS-Resume_HoldBody", snapTimeStr, returnedCount, totalCount) + "\n" + WidgetManager.Translate("#PS-Resume_HoldLimits");
				if (bodyText != m_sLastHoldBodyText)
				{
					m_sLastHoldBodyText = bodyText;
					if (m_wFreezeTimeCounterText)
						m_wFreezeTimeCounterText.SetText(bodyText);
				}

				if (m_wEmpty && m_wFill && (returnedCount != m_iLastHoldReturned || totalCount != m_iLastHoldTotal))
				{
					m_iLastHoldReturned = returnedCount;
					m_iLastHoldTotal = totalCount;
					float percent = 1.0;
					if (totalCount > 0)
					{
						float totalF = totalCount;
						percent = Math.Clamp(returnedCount / totalF, 0.0, 1.0);
					}
					HorizontalLayoutSlot.SetFillWeight(m_wEmpty, percent);
					HorizontalLayoutSlot.SetFillWeight(m_wFill, 1.0 - percent);
				}

				FitResumeHoldHeight();
				return;
			}

			ApplyLayoutMode(false);
			if (wasResumeHold || !m_bLastHardFreeze || m_fSmoothRemaining < 0 || m_fLastServerRemaining < 0)
			{
				m_fSmoothRemaining = remSec;
				m_fLastServerRemaining = remSec;
				m_bLastHardFreeze = true;
				m_eLastFreezePhase = phase;
				m_iLastDisplayedSecond = -1;

				if (m_wFreezeTimeCounterText)
					m_wFreezeTimeCounterText.SetColor(Color.Red);
				if (m_wEmpty)
					m_wEmpty.SetColor(Color.Red);
			}

			string title;
			if (freezeManager.IsStartupFreeze() || phase == PS_EFreezePhase.STARTUP)
				title = "#PS-Load_Time";
			else
				title = "#PS-Freeze_Pause";

			if (m_sLastTitleText != title)
			{
				m_sLastTitleText = title;
				if (m_wFreezeTimeText)
					m_wFreezeTimeText.SetText(title);
			}

			ApplySmoothCountdown(remSec, durSec);
			return;
		}

		if (phase == PS_EFreezePhase.ORDINARY)
		{
			ApplyLayoutMode(false);
			float remMs = freezeManager.GetCurrentFreezeTime();
			if (remMs <= 0)
			{
				m_wRoot.RemoveFromHierarchy();
				return;
			}

			float remSec = remMs / 1000.0;
			float durSec = freezeManager.GetEffectiveFreezeTime() / 1000.0;

			if (wasResumeHold || m_bLastHardFreeze || m_eLastFreezePhase != PS_EFreezePhase.ORDINARY || m_fSmoothRemaining < 0 || m_fLastServerRemaining < 0)
			{
				m_fSmoothRemaining = remSec;
				m_fLastServerRemaining = remSec;
				m_bLastHardFreeze = false;
				m_eLastFreezePhase = PS_EFreezePhase.ORDINARY;
				m_iLastDisplayedSecond = -1;

				if (m_wFreezeTimeCounterText)
					m_wFreezeTimeCounterText.SetColor(m_ColorOrange);
				if (m_wEmpty)
					m_wEmpty.SetColor(m_ColorOrange);
			}

			if (m_sLastTitleText != "#PS-Freeze_Time")
			{
				m_sLastTitleText = "#PS-Freeze_Time";
				if (m_wFreezeTimeText)
					m_wFreezeTimeText.SetText("#PS-Freeze_Time");
			}

			ApplySmoothCountdown(remSec, durSec);
			return;
		}

		m_wRoot.RemoveFromHierarchy();
	}

	protected void ApplySmoothCountdown(float serverRemSec, float durSec)
	{
		float dt = 0.0;
		if (GetGame() && GetGame().GetWorld())
			dt = GetGame().GetWorld().GetTimeSlice();

		if (serverRemSec != m_fLastServerRemaining)
		{
			float delta = serverRemSec - m_fSmoothRemaining;
			if (Math.AbsFloat(delta) > 1.5)
				m_fSmoothRemaining = serverRemSec;
			else
				m_fSmoothRemaining = Math.Lerp(m_fSmoothRemaining, serverRemSec, 0.2);

			m_fLastServerRemaining = serverRemSec;
		}

		m_fSmoothRemaining -= dt;
		if (m_fSmoothRemaining < 0)
			m_fSmoothRemaining = 0;

		if (m_wEmpty && m_wFill)
		{
			float percent = 1.0;
			if (durSec > 0)
				percent = Math.Clamp(m_fSmoothRemaining / durSec, 0.0, 1.0);

			HorizontalLayoutSlot.SetFillWeight(m_wEmpty, percent);
			HorizontalLayoutSlot.SetFillWeight(m_wFill, 1.0 - percent);
		}

		int totalSec = Math.Ceil(m_fSmoothRemaining);
		if (totalSec < 0)
			totalSec = 0;

		if (totalSec != m_iLastDisplayedSecond)
		{
			m_iLastDisplayedSecond = totalSec;
			int min = totalSec / 60;
			int sec = totalSec - min * 60;
			if (m_wFreezeTimeCounterText)
				m_wFreezeTimeCounterText.SetTextFormat("%1:%2", min.ToString(2), sec.ToString(2));
		}
	}
}