/*
    CalculateZoomFOV needs the FOV the optic magnifies relative to. Vanilla reads it from
    PlayerCamera::GetFocusFOV() and falls back to the full first person FOV for any other camera - so on our
    SCR_ManualCamera a 4x optic comes out at about 1x, and the objective edge scales by 1/pipFOV, shrinking
    the visible scope circle by the square of the same error. The spectated player streams its own.
*/
modded class SCR_2DOpticsComponent
{
    override static float CalculateZoomFOV(float magnification)
    {
        float referenceFov = PS_FirstPersonSpectatorView.GetSpectatedReferenceFov();
        if (referenceFov <= 0)
            return super.CalculateZoomFOV(magnification);

        // copied from SCR_2DOpticsComponent::CalculateZoomFOV (Game/UI/HUD/SCR_2DOpticsComponent.c)
        float referenceTan = Math.Tan(Math.DEG2RAD * (referenceFov * 0.5));
        return Math.RAD2DEG * 2 * Math.Atan2(referenceTan, magnification);
    }

    /*
        The base FOV is resolved once and cached for the lifetime of the component, and for a remote weapon
        that already happened with no streamed reference to work with (20.22 degrees on a 4x optic instead
        of 7.13). Recomputed outright rather than left for GetFovZoomed to redo lazily, which would happen
        wherever vanilla first asks and not necessarily where our reference exists.
    */
    void PS_SyncBaseFov(float streamedBaseFov)
    {
        // the player's own resolve, which happened against a reference FOV we cannot reconstruct
        if (streamedBaseFov > 0)
            m_fFovZoomed = streamedBaseFov;
        else if (m_fMagnification > 0)
            m_fFovZoomed = CalculateZoomFOV(m_fMagnification);
    }

    // the engine will not tick a remote proxy for us
    void PS_SpectatorPostFrame(IEntity owner, float timeSlice)
    {
        OnSightADSPostFrame(owner, timeSlice);
    }
}
