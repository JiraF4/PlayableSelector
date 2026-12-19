class PS_KillListEntry : SCR_ButtonBaseComponent
{
	protected int m_iKillIndex = -1;
	protected bool m_bFlyToKiller;
	protected FactionKey m_sTargetFaction;

	protected ImageWidget m_wCardBackground;
	protected PanelWidget m_wCardBorder;

	protected ref Color m_DefaultBgColor = Color.FromRGBA(4, 4, 4, 224);
	protected ref Color m_HoverBgColor = Color.FromRGBA(24, 24, 24, 240);
	protected ref Color m_DefaultBorderColor = Color.FromRGBA(31, 31, 31, 102);
	protected ref Color m_HoverBorderColor = Color.FromRGBA(226, 167, 65, 200);

	override void HandlerAttached(Widget w)
	{
		super.HandlerAttached(w);

		m_wCardBackground = ImageWidget.Cast(w.FindAnyWidget("CardBackground"));
		m_wCardBorder = PanelWidget.Cast(w.FindAnyWidget("CardBorder"));

		if (m_OnClicked)
			m_OnClicked.Insert(OnKillEntryClicked);
	}

	override void HandlerDeattached(Widget w)
	{
		if (m_OnClicked)
			m_OnClicked.Remove(OnKillEntryClicked);

		super.HandlerDeattached(w);
	}

	void SetKillTarget(int killIndex, bool flyToKiller, FactionKey targetFaction)
	{
		m_iKillIndex = killIndex;
		m_bFlyToKiller = flyToKiller;
		m_sTargetFaction = targetFaction;
	}

	protected bool IsFlyAllowed()
	{
		if (m_iKillIndex < 0)
			return false;

		PS_SpectatorMenu menu = PS_SpectatorMenu.s_SpectatorMenu;
		if (!menu)
			return false;

		if (menu.IsFirstPersonSpectatorLocked_C())
			return false;

		if (!m_sTargetFaction.IsEmpty() && m_sTargetFaction != "-" && menu.IsSpectatorEnemyFactionBlocked_C(m_sTargetFaction))
			return false;

		return true;
	}

	override bool OnMouseEnter(Widget w, int x, int y)
	{
		bool res = super.OnMouseEnter(w, x, y);
		if (IsFlyAllowed())
		{
			if (m_wCardBackground)
				m_wCardBackground.SetColor(m_HoverBgColor);
			if (m_wCardBorder)
				m_wCardBorder.SetColor(m_HoverBorderColor);
		}
		return res;
	}

	override bool OnMouseLeave(Widget w, Widget enterW, int x, int y)
	{
		bool res = super.OnMouseLeave(w, enterW, x, y);
		if (m_wCardBackground)
			m_wCardBackground.SetColor(m_DefaultBgColor);
		if (m_wCardBorder)
			m_wCardBorder.SetColor(m_DefaultBorderColor);
		return res;
	}

	protected void OnKillEntryClicked(SCR_ButtonBaseComponent button)
	{
		PS_SpectatorMenu menu = PS_SpectatorMenu.s_SpectatorMenu;
		if (!menu)
			return;

		menu.FlyCameraToKillEntry_C(m_iKillIndex, m_bFlyToKiller, m_sTargetFaction);
	}
}
