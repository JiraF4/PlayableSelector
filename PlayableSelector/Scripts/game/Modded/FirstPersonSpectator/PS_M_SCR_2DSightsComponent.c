/*
    Base class of every scripted optic. Sights ADS events reach remote proxies, and this class - unlike the
    PiP subclass - has no IsLocalControlledEntity() guard, so vanilla runs the whole activation for a weapon
    nobody here holds. Under spectate that lands before our reference FOV arrives, and the zoom levels and
    m_fFovZoomed are cached for the lifetime of the component, leaving the overlay sized off numbers nothing
    can correct. So only the sights PS_FirstPersonSpectatorView drives may run their lifecycle.
*/
modded class SCR_2DSightsComponent
{
    override protected void HandleSightActivation()
    {
        if (!PS_FirstPersonSpectatorView.IsDrivenSights(this))
            return;

        super.HandleSightActivation();
    }

    //------------------------------------------------------------------------------------------------
    override protected void HandleSightDeactivation()
    {
        if (!PS_FirstPersonSpectatorView.IsDrivenSights(this))
            return;

        super.HandleSightDeactivation();
    }

    //------------------------------------------------------------------------------------------------
    override protected void RegisterInputs()
    {
        // zoom and illumination RPC to the server and broadcast back, so a scroll of the watcher's wheel
        // would move the spectated player's optic for everyone in the session
        if (PS_FirstPersonSpectatorView.IsSpectateActive())
            return;

        super.RegisterInputs();
    }
}
