/*
    IsPIPActive() is one global flag shared by every optic, and callers dereference the PiP camera of
    whatever GetCurrentPIPSights() hands back without a null check. Spectate raises that flag through a
    remote weapon while vanilla still resolves through the local controlled entity - the watcher's own,
    inactive, camera null.
*/
modded class ArmaReforgerScripted
{
    override static SCR_2DPIPSightsComponent GetCurrentPIPSights()
    {
        SCR_2DPIPSightsComponent sights;

        // the sights the spectated player looks through, which in a turret the proxy does not know itself
        if (PS_FirstPersonSpectatorView.GetSpectatedCharacter())
            sights = SCR_2DPIPSightsComponent.Cast(PS_FirstPersonSpectatorView.GetSpectatedSights());
        else
            sights = super.GetCurrentPIPSights();

        if (!sights || !sights.GetPIPCamera())
            return null;

        return sights;
    }
}
