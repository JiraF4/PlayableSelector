//! @brief Non-interactive lobby header tile for an alliance of 2+ factions.
//! Path: UI/Lobby/AllianceHeader.layout
class PS_AllianceHeader : SCR_ScriptedWidgetComponent
{
	protected ImageWidget m_wAllianceColor;
	protected ImageWidget m_wAllianceFlag;
	protected TextWidget m_wAllianceName;
	protected TextWidget m_wAllianceCounter;

	override void HandlerAttached(Widget w)
	{
		super.HandlerAttached(w);

		m_wAllianceColor = ImageWidget.Cast(w.FindAnyWidget("AllianceColor"));
		m_wAllianceFlag = ImageWidget.Cast(w.FindAnyWidget("AllianceFlag"));
		m_wAllianceName = TextWidget.Cast(w.FindAnyWidget("AllianceName"));
		m_wAllianceCounter = TextWidget.Cast(w.FindAnyWidget("AllianceCounter"));
	}

	void SetAlliance(notnull PS_AllianceGroup group, int totalCount, int totalMaxCount, int totalLockedCount)
	{
		if (m_wAllianceName)
			m_wAllianceName.SetText(group.GetDisplayName());

		if (m_wAllianceColor && group.m_AllianceColor)
			m_wAllianceColor.SetColor(group.m_AllianceColor);

		if (m_wAllianceFlag)
		{
			if (group.m_sAllianceFlag != "")
			{
				m_wAllianceFlag.LoadImageTexture(0, group.m_sAllianceFlag);
				m_wAllianceFlag.SetVisible(true);
				if (m_wAllianceName)
				{
					FrameSlot.SetPosX(m_wAllianceName, 50);
					FrameSlot.SetSizeX(m_wAllianceName, 126);
				}
			}
			else
			{
				m_wAllianceFlag.SetVisible(false);
				if (m_wAllianceName)
				{
					FrameSlot.SetPosX(m_wAllianceName, 14);
					FrameSlot.SetSizeX(m_wAllianceName, 162);
				}
			}
		}

		if (m_wAllianceCounter)
		{
			int available = totalMaxCount - totalLockedCount;
			if (available <= 0)
				m_wAllianceCounter.SetText("#PS_Lobby_Locked");
			else
				m_wAllianceCounter.SetText(totalCount.ToString() + " / " + available.ToString());
		}
	}
}
