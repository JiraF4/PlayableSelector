/**
 * @brief Compact icon button with a localized tooltip key for PS_BriefingPlansPanel.
 * @note Emits m_OnTooltipHover(this, entered) on mouse enter/leave and clears the invoker in HandlerDeattached.
 */
class PS_BriefingPlanIconButton : SCR_ButtonBaseComponent
{
	[Attribute("", UIWidgets.EditBox, "Localization key shown in tooltip on hover")]
	protected string m_sTooltipKey;

	ref ScriptInvoker m_OnTooltipHover = new ScriptInvoker();

	string GetTooltipKey()
	{
		return m_sTooltipKey;
	}

	override bool OnMouseEnter(Widget w, int x, int y)
	{
		if (m_OnTooltipHover)
			m_OnTooltipHover.Invoke(this, true);

		return super.OnMouseEnter(w, x, y);
	}

	override bool OnMouseLeave(Widget w, Widget enterW, int x, int y)
	{
		if (m_OnTooltipHover)
			m_OnTooltipHover.Invoke(this, false);

		return super.OnMouseLeave(w, enterW, x, y);
	}

	override void HandlerDeattached(Widget w)
	{
		if (m_OnTooltipHover)
			m_OnTooltipHover.Clear();

		super.HandlerDeattached(w);
	}
}
