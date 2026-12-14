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

    // the overlay as the local player sees it this frame, for the spectator body - see PS_FirstPersonOptic
    protected static SCR_2DOpticsComponent s_PS_LocalOverlayOptic;
    protected static ref array<float> s_aPS_LocalOverlay = {};

    /*
        Spectated player: the OVERLAY values, see PS_FirstPersonOptic. False, leaving values alone, unless the
        overlay is up for this optic right now.
    */
    static bool PS_WriteOpticValues(SCR_2DOpticsComponent optic, notnull array<float> values)
    {
        if (!optic || optic != s_PS_LocalOverlayOptic || s_aPS_LocalOverlay.Count() != PS_FirstPersonOptic.OVERLAY_VALUES)
            return false;

        values.Copy(s_aPS_LocalOverlay);
        return true;
    }

    /*
        Whether this display ticks at all is decided above it, and for a spectator the answer is no:
        SCR_InfoDisplayExtended works out which camera the player is in from a character camera handler on the
        controlled entity, finds none, and falls back to EShowGUI.WITHOUT_ENTITY - which the vanilla optic
        element does not carry. With that gate shut DisplayUpdate never runs, and DisplayUpdate is the only
        thing that lays the overlay out: the optic announces itself through a global invoker the gate does not
        reach, so a watcher who controls no character gets the ocular at its layout default in a screen corner
        with the fills blacking the rest of the screen out. The gate is opened only for an entity-less watcher
        and only while the stream drives the optic - a player with a character keeps the vanilla rules, and a
        spectator without a view keeps never showing anyone else's scope.
    */
    protected static ref SCR_2DOpticsDisplay s_PS_Display;
    protected bool m_bPS_Driven;
    protected bool m_bPS_GateWasOpen;

    override protected void DisplayStartDraw(IEntity owner)
    {
        super.DisplayStartDraw(owner);

        s_PS_Display = this;
        PS_DriveOverlay(PS_FirstPersonSpectatorView.IsSpectateActive());
    }

    override protected void DisplayStopDraw(IEntity owner)
    {
        if (s_PS_Display == this)
            s_PS_Display = null;

        PS_DriveOverlay(false);

        super.DisplayStopDraw(owner);
    }

    // vanilla recomputes the gate on every state change it watches; while the stream drives the optic the
    // answer has to stay ours
    override void Show(bool show, float speed = UIConstants.FADE_RATE_INSTANT, EAnimationCurve curve = EAnimationCurve.LINEAR)
    {
        if (m_bPS_Driven)
            m_bCanShow = true;

        super.Show(show, speed, curve);
    }

    protected void PS_DriveOverlay(bool driven)
    {
        // a watcher who does control a character is laid out by the vanilla rules already
        if (driven && m_CameraHandler)
            return;

        if (driven)
        {
            if (m_bPS_Driven)
                return;

            m_bPS_GateWasOpen = m_bCanShow;
            m_bPS_Driven = true;
            m_bCanShow = true;
            return;
        }

        if (!m_bPS_Driven)
            return;

        m_bCanShow = m_bPS_GateWasOpen;
        m_bPS_Driven = false;
    }

    // the view calls this on both ends of a view; the display may not exist yet when one starts, so
    // DisplayStartDraw applies whatever the answer is by the time it does
    static void PS_SetSpectatorDriven(bool driven)
    {
        if (s_PS_Display)
            s_PS_Display.PS_DriveOverlay(driven);
    }

    override protected void DisplayUpdate(IEntity owner, float timeSlice)
    {
        if (!PS_FirstPersonSpectatorView.IsSpectateActive())
        {
            super.DisplayUpdate(owner, timeSlice);
            PS_CaptureLocalOverlay();

            // one call per frame, late enough that our own character, camera and overlay are final
            PS_FirstPersonSpectatorComponent.OnLocalFrameEnd();
            return;
        }

        if (!PS_FirstPersonSpectatorView.IsOverlayTheSightPath())
        {
            if (m_wRoot && m_wRoot.IsVisible())
                m_wRoot.SetVisible(false);

            if (m_wBlur)
                m_wBlur.SetIntensity(0);

            return;
        }

        // the spectated player's own overlay, shown as it was - see PS_FirstPersonOptic
        array<float> streamed = PS_FirstPersonSpectatorView.GetBodyOptic(PS_FirstPersonOptic.OVERLAY);
        if (streamed && PS_ApplyOverlay(streamed))
            return;

        // nothing lays a picture out without the optic it reads, and GetOpticData dereferences it outright
        if (!m_Optic)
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
        if (values.Count() != PS_FirstPersonOptic.OVERLAY_VALUES || !PS_HasOverlayWidgets())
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
