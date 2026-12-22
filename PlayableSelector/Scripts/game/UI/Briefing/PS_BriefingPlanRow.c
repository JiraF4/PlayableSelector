//! Row widget component representing one saved plan entry in PS_BriefingPlansPanel.
class PS_BriefingPlanRow : SCR_ButtonBaseComponent
{
	protected TextWidget m_wNameText;
	protected TextWidget m_wCountsText;
	protected ImageWidget m_wSelectionStripe;
	protected PS_BriefingPlanEntry m_Plan;

	override void HandlerAttached(Widget w)
	{
		super.HandlerAttached(w);

		m_wNameText = TextWidget.Cast(w.FindAnyWidget("PlanNameText"));
		m_wCountsText = TextWidget.Cast(w.FindAnyWidget("PlanCountsText"));
		m_wSelectionStripe = ImageWidget.Cast(w.FindAnyWidget("SelectionStripe"));
		SetSelectedState(false);
	}

	void Setup(notnull PS_BriefingPlanEntry plan, bool selected)
	{
		m_Plan = plan;

		if (m_wNameText)
			m_wNameText.SetText(plan.m_sName);

		if (m_wCountsText)
			m_wCountsText.SetTextFormat("%1 / %2", plan.GetMarkerCount().ToString(), plan.GetLineCount().ToString());

		SetSelectedState(selected);
	}

	PS_BriefingPlanEntry GetPlan()
	{
		return m_Plan;
	}

	void SetSelectedState(bool selected)
	{
		SetToggled(selected, false, false, true);
		if (m_wSelectionStripe)
			m_wSelectionStripe.SetVisible(selected);
	}
}
