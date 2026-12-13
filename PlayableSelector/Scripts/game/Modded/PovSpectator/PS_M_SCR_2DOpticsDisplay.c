/*
    The flat 2D optic overlay. It must keep running while the spectated player is on the 2D scopes setting
    and must not when we render PiP: it latches onto the optic through the global s_On2DOpticADSChanged
    either way, and Activate() raises the blur to 0.75 with only DisplayUpdate - written around the local
    player - ever walking it back down.
*/
modded class SCR_2DOpticsDisplay
{
    // the screen in layout units: capture and apply have to agree on them
    protected static bool PS_GetLayoutScreen(out float width, out float height)
    {
        WorkspaceWidget workspace = GetGame().GetWorkspace();
        if (!workspace)
            return false;

        workspace.GetScreenSize(width, height);
        width = workspace.DPIUnscale(width);
        height = workspace.DPIUnscale(height);
        return true;
    }

    // the overlay as the local player sees it this frame, for the spectator body - see PS_PovOptic
    protected static SCR_2DOpticsComponent s_PS_LocalOverlayOptic;
    protected static ref array<float> s_aPS_LocalOverlay = {};

    /*
        Spectated player: the OVERLAY values, see PS_PovOptic. False, leaving values alone, unless the
        overlay is up for this optic right now.
    */
    static bool PS_WriteOpticValues(SCR_2DOpticsComponent optic, notnull array<float> values)
    {
        if (!optic || optic != s_PS_LocalOverlayOptic || s_aPS_LocalOverlay.Count() != PS_PovOptic.OVERLAY_VALUES)
            return false;

        values.Copy(s_aPS_LocalOverlay);
        return true;
    }

    override protected void DisplayUpdate(IEntity owner, float timeSlice)
    {
        if (!PS_PovSpectatorView.IsSpectateActive())
        {
            super.DisplayUpdate(owner, timeSlice);
            PS_CaptureLocalOverlay();

            // one call per frame, late enough that our own character, camera and overlay are final
            PS_PovSpectatorComponent.OnLocalFrameEnd();
            return;
        }

        if (!PS_PovSpectatorView.IsOverlayTheSightPath())
        {
            if (m_wRoot && m_wRoot.IsVisible())
                m_wRoot.SetVisible(false);

            if (m_wBlur)
                m_wBlur.SetIntensity(0);

            return;
        }

        // the spectated player's own overlay, shown as it was - see PS_PovOptic
        array<float> streamed = PS_PovSpectatorView.GetBodyOptic(PS_PovOptic.OVERLAY);
        if (streamed && PS_ApplyOverlay(streamed))
            return;

        // both are latched behind change checks that never fire for us: the optic component stays the same
        // while the values behind it are corrected as the stream settles
        GetOpticData();
        UpdateCurrentFov(true);

        /*
            Vanilla gates the rest of the update on the local player aiming, none of which is true here, and
            bails out before MoveScopeWidgets - leaving the ocular pinned at the layout default in a screen
            corner. Borrowed for this one call: the rest of the display reads it.
        */
        bool wasInADS = m_bInADS;
        m_bInADS = true;
        super.DisplayUpdate(owner, timeSlice);
        m_bInADS = wasInADS;
    }

    protected bool PS_HasOverlayWidgets()
    {
        return m_wRoot && m_wFrontFillLeft && m_wFrontFillTop && m_wRearFillLeft && m_wRearFillTop && m_wSizeLayoutObjective
            && m_wSizeLayoutRear && m_wOverlayReticles && m_wImgReticle && m_wBlur && m_wImgCover;
    }

    /*
        The finished layout rather than the angles behind it: those come from the sight against the camera,
        which on the watcher is the trailing real weapon against the body's eye. Positions are kept from
        the screen centre in units of screen height, so another resolution or aspect ratio composes the same.
    */
    protected void PS_CaptureLocalOverlay()
    {
        s_PS_LocalOverlayOptic = null;
        s_aPS_LocalOverlay.Clear();

        if (!m_Optic || !PS_HasOverlayWidgets() || !m_wRoot.IsVisible())
            return;

        float width, height;
        if (!PS_GetLayoutScreen(width, height))
            return;
        if (height <= 0)
            return;

        vector reticleSize = FrameSlot.GetSize(m_wOverlayReticles);
        float coverVisible = 0;
        if (m_wImgCover.IsVisible())
            coverVisible = 1;

        s_aPS_LocalOverlay = {
            (m_wFrontFillLeft.GetWidthOverride() - width * 0.5) / height,
            (m_wFrontFillTop.GetHeightOverride() - height * 0.5) / height,
            (m_wRearFillLeft.GetWidthOverride() - width * 0.5) / height,
            (m_wRearFillTop.GetHeightOverride() - height * 0.5) / height,
            m_fObjectiveSize / height,
            m_fVignetteSize / height,
            reticleSize[0] / height,
            m_wImgReticle.GetRotation(),
            m_fReticleOffsetX,
            m_fReticleOffsetY,
            m_wBlur.GetIntensity(),
            m_wRoot.GetOpacity(),
            coverVisible
        };

        s_PS_LocalOverlayOptic = m_Optic;
    }

    // the order PS_CaptureLocalOverlay writes
    protected bool PS_ApplyOverlay(notnull array<float> values)
    {
        if (values.Count() != PS_PovOptic.OVERLAY_VALUES || !PS_HasOverlayWidgets())
            return false;

        float width, height;
        if (!PS_GetLayoutScreen(width, height))
            return false;

        m_wRoot.SetVisible(true);
        m_wRoot.SetOpacity(values[11]);
        m_wImgCover.SetVisible(values[12] >= 0.5);

        m_wFrontFillLeft.SetWidthOverride(width * 0.5 + values[0] * height);
        m_wFrontFillTop.SetHeightOverride(height * 0.5 + values[1] * height);
        m_wRearFillLeft.SetWidthOverride(width * 0.5 + values[2] * height);
        m_wRearFillTop.SetHeightOverride(height * 0.5 + values[3] * height);

        m_fObjectiveSize = values[4] * height;
        m_fVignetteSize = values[5] * height;
        m_wSizeLayoutObjective.SetWidthOverride(m_fObjectiveSize);
        m_wSizeLayoutObjective.SetHeightOverride(m_fObjectiveSize);
        m_wSizeLayoutRear.SetWidthOverride(m_fVignetteSize);
        m_wSizeLayoutRear.SetHeightOverride(m_fVignetteSize);

        float reticleSize = values[6] * height;
        FrameSlot.SetSize(m_wOverlayReticles, reticleSize, reticleSize);

        // angular, and resolved against our camera FOV - which is the sender's, streamed with the pose
        m_fReticleOffsetX = values[8];
        m_fReticleOffsetY = values[9];
        SetReticleOffset(m_fReticleOffsetX, m_fReticleOffsetY);

        float roll = values[7];
        m_wImgReticle.SetRotation(roll);
        m_wImgCover.SetRotation(roll);

        if (m_wImgReticleGlow)
            m_wImgReticleGlow.SetRotation(roll);

        if (m_wImgFilter)
            m_wImgFilter.SetRotation(roll);

        if (m_wImgScratches && m_Optic)
            m_wImgScratches.SetRotation(roll + m_Optic.GetScratchesRoll());

        m_wBlur.SetIntensity(values[10]);
        return true;
    }
}
