class PS_FirstPersonInfoPanelComponent : SCR_ScriptedWidgetComponent
{
    protected static bool s_bDebugVisible;  // off until an admin or the Game Master turns it on

    protected Widget m_Root;
    protected TextWidget m_TargetNameW;
    protected TextWidget m_TargetStatusW;
    protected Widget m_DebugW;
    protected TextWidget m_DebugClockW;
    protected TextWidget m_SightsW;
    protected Widget m_SightsHeaderW;

    protected PS_SpectatorOutline m_XRay;
    protected ref PS_FirstPersonDebug m_Debug = new PS_FirstPersonDebug();

    override void HandlerAttached(Widget w)
    {
        super.HandlerAttached(w);

        m_Root = w;
        m_TargetNameW = TextWidget.Cast(w.FindAnyWidget("TargetName"));
        m_TargetStatusW = TextWidget.Cast(w.FindAnyWidget("TargetStatus"));
        m_DebugW = w.FindAnyWidget("DebugPanel");
        m_DebugClockW = TextWidget.Cast(w.FindAnyWidget("DebugClock"));
        m_SightsW = TextWidget.Cast(w.FindAnyWidget("SightsText"));
        m_SightsHeaderW = w.FindAnyWidget("SightsHeader");

        if (m_DebugW)
            m_DebugW.SetVisible(IsDebugEnabled());
    }

    // the renderer whose state the nameplate reports; null reads as off
    void SetXRay(PS_SpectatorOutline xray)
    {
        m_XRay = xray;
    }

    void SetVisible(bool visible)
    {
        if (m_Root)
            m_Root.SetVisible(visible);
    }

    override bool IsVisible()
    {
        return super.IsVisible() && m_Root && m_Root.IsVisible();
    }

    void ToggleDebug()
    {
        s_bDebugVisible = !s_bDebugVisible;
        if (m_DebugW)
            m_DebugW.SetVisible(IsDebugEnabled());
    }

    void Update()
    {
        PS_FirstPersonSpectatorView view = PS_FirstPersonSpectatorView.GetInstance();
        if (!view.IsActive())
            return;

        UpdateNameplate(view);

        if (IsDebugEnabled() && m_Debug.Update(view))
            ShowDebug();
    }

    // the panel reaches into the stream internals, so only the people who run the server get to see it
    protected bool IsDebugEnabled()
    {
        return s_bDebugVisible && PS_FirstPersonAccess.IsPrivilegedLocal();
    }

    protected void UpdateNameplate(notnull PS_FirstPersonSpectatorView view)
    {
        SetText(m_TargetNameW, view.GetTargetName());

        PS_SpectatorMenu spectatorMenu = PS_SpectatorMenu.s_SpectatorMenu;
        bool locked = spectatorMenu && spectatorMenu.IsFirstPersonSpectatorLocked_C();
        bool xrayEnabled = m_XRay && m_XRay.IsEnabled();

        if (!view.HasSignal())
            SetText(m_TargetStatusW, "#PS-FirstPerson_WaitingForSignal");
        else if (locked && xrayEnabled)
            SetText(m_TargetStatusW, WidgetManager.Translate("#PS-FirstPerson_LockedHintXRay", m_XRay.GetRange().ToString(1, 0)));
        else if (locked)
            // the exit hint would lie here: the lock keeps the watcher in someone's first person
            SetText(m_TargetStatusW, "#PS-FirstPerson_LockedHint");
        else if (xrayEnabled)
            SetText(m_TargetStatusW, string.Format("X-Ray  %1 m", m_XRay.GetRange().ToString(1, 0)));
        else
            // the only way back out that is always on screen; leaving also answers to V
            SetText(m_TargetStatusW, "#PS-FirstPerson_ExitHint");
    }

    protected void ShowDebug()
    {
        SetText(m_DebugClockW, m_Debug.m_sHeader);
        ShowSection("Target", m_Debug.m_Target);
        ShowSection("Network", m_Debug.m_Network);
        ShowSection("Body", m_Debug.m_Body);
        ShowSection("Window", m_Debug.m_Window);

        bool isAiming = !m_Debug.m_sSights.IsEmpty();
        if (m_SightsHeaderW)
            m_SightsHeaderW.SetVisible(isAiming);

        if (m_SightsW)
            m_SightsW.SetVisible(isAiming);

        SetText(m_SightsW, m_Debug.m_sSights);
    }

    protected void ShowSection(string name, notnull PS_FirstPersonDebugRows rows)
    {
        SetText(TextWidget.Cast(m_DebugW.FindAnyWidget(name + "Labels")), SCR_StringHelper.Join("\n", rows.m_aLabels));
        SetText(TextWidget.Cast(m_DebugW.FindAnyWidget(name + "Values")), SCR_StringHelper.Join("\n", rows.m_aValues));
    }

    protected void SetText(TextWidget widget, string text)
    {
        if (widget)
            widget.SetText(text);
    }
}
