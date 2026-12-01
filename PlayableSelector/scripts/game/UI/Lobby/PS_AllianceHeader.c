//! @brief Visual alliance container in PS_CoopLobby holding a header and child faction cards.
//! Path: {D9359CB8A92A6565}UI/Lobby/AllianceHeader.layout
class PS_AllianceHeader : SCR_ScriptedWidgetComponent
{
	protected ImageWidget m_wAllianceBackground;
	protected TextWidget m_wAllianceName;
	protected TextWidget m_wAllianceSubtitle;
	protected VerticalLayoutWidget m_wAllianceFactions;

	override void HandlerAttached(Widget w)
	{
		super.HandlerAttached(w);

		m_wAllianceBackground = ImageWidget.Cast(w.FindAnyWidget("AllianceBackground"));
		m_wAllianceName = TextWidget.Cast(w.FindAnyWidget("AllianceName"));
		m_wAllianceSubtitle = TextWidget.Cast(w.FindAnyWidget("AllianceSubtitle"));
		m_wAllianceFactions = VerticalLayoutWidget.Cast(w.FindAnyWidget("AllianceFactions"));
	}

	VerticalLayoutWidget GetFactionsContainer()
	{
		return m_wAllianceFactions;
	}

	void SetAlliance(notnull PS_AllianceGroup group)
	{
		if (m_wAllianceName)
			m_wAllianceName.SetText(group.GetDisplayName());

		if (m_wAllianceBackground && group.m_AllianceColor)
			m_wAllianceBackground.SetColor(group.m_AllianceColor);
	}

	void SetCount(int count, int maxCount)
	{
		if (m_wAllianceSubtitle)
			m_wAllianceSubtitle.SetText(count.ToString() + " / " + maxCount.ToString());
	}
}
