/*
    Which of the two optic render paths runs is a per client setting, read on whichever machine calls
    HandleSightActivation - the watcher's under spectate. They are not interchangeable, because the camera we
    stream differs with the choice: 2D scopes carry the zoomed optic FOV, PiP stays wide and keeps the
    magnification in the render target. So mirror the player's setting, which is only safe because
    activation is gated - see IsDrivenSights.
*/
modded class SCR_Global
{
    override static bool IsScope2DEnabled()
    {
        if (PS_FirstPersonSpectatorView.IsSpectateActive())
            return PS_FirstPersonSpectatorView.IsSpectatedScope2D();

        return super.IsScope2DEnabled();
    }
}
