class PS_FirstPersonPoseSample
{
    float m_fLocalTime;     // world time (ms) at which we received it
    vector m_vPosition;
    vector m_vAngles;
    float m_fFov;
    int m_iFlags;
}

/*
    Client side half of first person spectate: owns the camera, plays back the stream that
    PS_FirstPersonSpectatorComponent delivers, and keeps the spectated character renderable from inside.
*/
class PS_FirstPersonSpectatorView
{
    // playback lag; every extra ms is extra sight misalignment as the weapon sways
    protected static const float INTERP_DELAY_MS = 50.0;
    protected static const int MAX_SAMPLES = 32;
    protected static const float HEAD_FADE_RESTORE_DIST = 1000.0;
    protected static const float MIN_REFERENCE_FOV = 5.0;
    protected static const float MAX_REFERENCE_FOV = 120.0;
    protected static const float EXIT_PULLBACK = 3.0;

    // poses captured in different spaces must never be blended together
    protected static const int SPACE_MASK = PS_EFirstPersonStateFlags.RELATIVE_TO_HAND | PS_EFirstPersonStateFlags.WORLD_SPACE;

    protected static ref PS_FirstPersonSpectatorView s_Instance;

    protected bool m_bIsActive;
    protected int m_iTargetPlayerId = -1;

    // held over the editor closing, see Start
    protected int m_iPendingTargetPlayerId = -1;
    protected string m_sPendingTargetName;
    protected vector m_vPendingTargetPosition;

    protected string m_sTargetName;
    protected string m_sTargetContext = "-";
    protected float m_fTargetFocusFov;
    protected float m_fReticleScale;
    protected float m_fOpticBaseFov;      // the player's own, see PS_M_SCR_2DOpticsComponent
    protected RplId m_TargetCharacterId = RplId.Invalid();
    protected RplId m_ResolvedCharacterId = RplId.Invalid();
    protected SCR_ChimeraCharacter m_TargetCharacter;
    protected SCR_CharacterCameraHandlerComponent m_TargetCameraHandler;
    protected SCR_2DOpticsComponent m_SpectatedSights;    // a weapon sight, or the binoculars gadget
    protected BaseWeaponComponent m_ADSWeapon;      // ours to lower again
    protected TurretControllerComponent m_ScopedTurret;   // its muzzle smoke cut as for the gunner, see UpdateSpectatedTurretMuzzle

    protected SightsComponent m_DofSight;   // the sights aimed through; null outside them
    protected bool m_bDofOutsideSights;
    protected int m_iDofCamera = -1;
    protected ref SCR_DepthOfFieldEffect m_Dof;
    protected DepthOfFieldTypes m_DofType;
    protected int m_iDofFocusDistance;

    protected ref array<ref PS_FirstPersonPoseSample> m_aSamples = {};
    protected int m_iLastSeq;
    protected int m_iCameraFrames;          // accepted, for the debug panel's rate
    protected int m_iLastCameraFrame;

    // logged every STATS_MS while spectating, whatever shows the picture; also the panel's LAST 10 S
    protected static const int STATS_MS = 10000;
    protected int m_iStatsStart;
    protected int m_iStatsCameraFrames;
    protected ref PS_FirstPersonDebugRows m_StatsRows;

    // stands in for the target while it can, see PS_FirstPersonBody
    protected ref PS_FirstPersonBody m_Body = new PS_FirstPersonBody();

    protected PS_ManualCameraSpectator m_Camera;
    // the spectator belongs to the host: whether we had to bring it up
    protected bool m_bOwnsSpectator;
    protected bool m_bHasPose;
    protected vector m_vPosePosition;       // in the space named by m_iFlags
    protected vector m_vPoseAngles;
    protected vector m_vWorldCameraPosition;
    protected float m_fFov;
    protected int m_iFlags;
    protected bool m_bTargetMapOpen;

    static PS_FirstPersonSpectatorView GetInstance()
    {
        if (!s_Instance)
            s_Instance = new PS_FirstPersonSpectatorView();
        return s_Instance;
    }

    bool IsActive()
    {
        return m_bIsActive;
    }

    int GetTargetPlayerId()
    {
        return m_iTargetPlayerId;
    }

    string GetTargetName()
    {
        return m_sTargetName;
    }

    string GetTargetContext()
    {
        return m_sTargetContext;
    }

    float GetFov()
    {
        return m_fFov;
    }

    float GetTargetFocusFov()
    {
        return m_fTargetFocusFov;
    }

    int GetStateFlags()
    {
        return m_iFlags;
    }

    bool HasSignal()
    {
        return m_bHasPose || m_Body.IsShown();
    }

    vector GetCameraPosition()
    {
        return m_vWorldCameraPosition;
    }

    SCR_ChimeraCharacter GetTargetCharacter()
    {
        return m_TargetCharacter;
    }

    PS_FirstPersonBody GetBody()
    {
        return m_Body;
    }

    int GetCameraFrameCount()
    {
        return m_iCameraFrames;
    }

    int GetCameraFrameAge()
    {
        return System.GetTickCount() - m_iLastCameraFrame;
    }

    int GetSampleCount()
    {
        return m_aSamples.Count();
    }

    // what the picture on screen is made from, and why not the body
    string GetModeInfo()
    {
        if (m_Body.IsShown())
            return "body";

        if (!m_bHasPose)
            return "nothing: " + m_Body.GetFailure();

        if (IsCameraStreamNewer())
            return "camera stream: sender sends no body";

        if (!m_TargetCharacter)
            return "camera stream: target character not streamed in";

        return "camera stream: " + m_Body.GetFailure();
    }

    // the last STATS_MS window; null until the first one is over
    PS_FirstPersonDebugRows GetStatsRows()
    {
        return m_StatsRows;
    }

    string GetSightsInfo()
    {
        BaseSightsComponent sights = ResolveSpectatedSights();
        if (!sights)
            return "no sights";

        // ads: sights then weapon, both raised by hand in UpdateSpectatedWeaponADS. col: whether the
        // engine concluded from them that the reticle exists.
        string className = string.Format("%1 ads %2%3",
            sights.Type().ToString(),
            sights.IsSightADSActive(),
            m_ADSWeapon && m_ADSWeapon.IsSightADSActive());

        BaseCollimatorSightsComponent collimator = BaseCollimatorSightsComponent.Cast(sights);
        if (collimator)
            className = string.Format("%1 col %2%3", className, collimator.IsSightActive(), GetCollimatorReticleInfo(collimator));

        if (!m_SpectatedSights)
            return className + " (not driven)";

        if (!IsOverlayTheSightPath())
            return className + " (PiP)";

        return className + " (2D overlay)";
    }

    /*
        Gives a spectated collimator the reticle the player has, through the callback the engine pushes its
        own values in on - see PS_M_SCR_CollimatorSightsComponent.

        Scale: the engine measures from the eye it thinks is aiming, and a proxy has no ADS camera, so that
        eye is the world origin and the scale collapses to ~5e-5 - one texel stretched over the glass. It
        cannot be recomputed from the sight's geometry (out by 1.18x on one sight, 0.47x on another), so
        the player's own constant is streamed, and the distance behind it divides out of the two scales.

        Offset: eye off the sight axis, in units of the angle the texture spans. Recomputed rather than
        streamed - it answers to this frame. v is negated because the texture runs down.
    */
    static void CorrectCollimatorReticle(notnull BaseCollimatorSightsComponent collimator, inout float u, inout float v, inout float uScale, inout float vScale)
    {
        if (!IsSpectateActive() || !s_Instance.m_ADSWeapon || s_Instance.m_fReticleScale <= 0)
            return;

        if (BaseCollimatorSightsComponent.Cast(s_Instance.ResolveSpectatedSights()) != collimator)
            return;

        // with the body up, the sender's own placement - it was made against the same eye we show
        array<float> streamed = s_Instance.m_Body.GetPresentedOptic(PS_FirstPersonOptic.COLLIMATOR);
        if (streamed)
        {
            u = streamed[0];
            v = streamed[1];
            uScale = streamed[2];
            vScale = streamed[3];
            return;
        }

        float engineScale = uScale;

        uScale = s_Instance.m_fReticleScale;
        vScale = s_Instance.m_fReticleScale;

        float angularSize = collimator.GetReticleAngularSize();
        float portion = collimator.GetReticlePortion();
        if (angularSize <= 0 || portion <= 0)
            return;

        vector sightTransform[4];
        if (!collimator.GetSightsTransform(sightTransform))
            return;

        vector sightPosition = collimator.GetSightsFrontPosition();
        vector toSight = sightPosition - s_Instance.m_vWorldCameraPosition;

        // eye to reticle plane, which is no point the sights expose
        float reticleDistance = engineScale * sightPosition.Length() / s_Instance.m_fReticleScale;
        if (reticleDistance <= 0)
            return;

        float textureUnit = 1 / (reticleDistance * Math.DEG2RAD * angularSize / portion);

        u = vector.Dot(toSight, sightTransform[0]) * textureUnit;
        v = -vector.Dot(toSight, sightTransform[1]) * textureUnit;
    }

    // ours against the streamed one; a 5e-5 is the engine's, meaning the correction did not run
    protected string GetCollimatorReticleInfo(notnull BaseCollimatorSightsComponent collimator)
    {
        IEntity owner = collimator.GetOwner();
        if (!owner)
            return string.Empty;

        SCR_CollimatorControllerComponent controller = SCR_CollimatorControllerComponent.Cast(owner.FindComponent(SCR_CollimatorControllerComponent));
        if (!controller)
            return " no controller";

        return string.Format(" x%1/%2",
            controller.m_fUScale.ToString(1, 3),
            m_fReticleScale.ToString(1, 3));
    }

    /*
        What SCR_2DOpticsDisplay::UpdateScale sizes the ocular from. mis has to stay near zero, zoom is the
        base FOV every widget divides by and must not move when the player zooms, step is ours against the
        streamed one.
    */
    string GetOverlayGeometryInfo()
    {
        if (!m_SpectatedSights)
            return "-";

        if (!IsOverlayTheSightPath())
            return BuildPipGeometryInfo();

        CameraManager cameraManager = GetGame().GetCameraManager();
        WorkspaceWidget workspace = GetGame().GetWorkspace();
        if (!cameraManager || !cameraManager.CurrentCamera() || !workspace)
            return "-";

        vector misalignment = m_SpectatedSights.GetMisalignmentAngles(cameraManager.CurrentCamera());

        float uiScale = workspace.DPIUnscale(workspace.GetHeight());
        float baseFov = m_SpectatedSights.GetFovZoomed();

        float ocular;
        if (baseFov > 0)
            ocular = m_SpectatedSights.GetObjectiveFov() * m_SpectatedSights.GetObjectiveScale() * uiScale / baseFov;

        int step = -1, steps;
        SCR_BaseVariableSightsFOVInfo fovInfo = PS_FirstPersonSpectatorComponent.GetZoomInfo(m_SpectatedSights);
        if (fovInfo)
        {
            step = fovInfo.GetCurrentIndex();
            steps = fovInfo.GetCount();
        }

        string stepInfo = string.Format("%1/%2 want %3",
            step.ToString(),
            steps.ToString(),
            PS_FirstPersonSpectatorComponent.UnpackIndex(m_iFlags, PS_FirstPersonSpectatorComponent.ZOOM_INDEX_SHIFT).ToString());

        return string.Format("mis %1/%2 mag %3 zoom %4/%9 cur %5 step %6 objFov %7 ocular %8",
            misalignment[0].ToString(1, 1),
            misalignment[1].ToString(1, 1),
            m_SpectatedSights.GetMagnification().ToString(1, 2),
            baseFov.ToString(1, 2),
            m_SpectatedSights.GetFOV().ToString(1, 2),
            stepInfo,
            m_SpectatedSights.GetObjectiveFov().ToString(1, 2),
            ocular.ToString(1, 0),
            m_fOpticBaseFov.ToString(1, 2));
    }

    /*
        main is what vanilla thinks the main camera FOV is, cam what it really is. Equal for the player by
        construction; if they differ here the PiP lens is magnified to fit by that ratio and reads as blur.
    */
    protected string BuildPipGeometryInfo()
    {
        SCR_2DPIPSightsComponent pipSights = SCR_2DPIPSightsComponent.Cast(m_SpectatedSights);
        if (!pipSights)
            return "-";

        SCR_PIPCamera pipCamera = pipSights.GetPIPCamera();
        if (!pipCamera)
            return "no pip camera";

        return string.Format("pip %1 main %2 cam %3",
            pipCamera.GetVerticalFOV().ToString(1, 2),
            pipSights.GetMainCameraFOV().ToString(1, 2),
            m_fFov.ToString(1, 2));
    }

    // The statics below are called by modded vanilla code every frame, so they never create the instance.

    static bool IsSpectateActive()
    {
        return s_Instance && s_Instance.m_bIsActive;
    }

    // the character modded vanilla sights code should treat as "ours"
    static SCR_ChimeraCharacter GetSpectatedCharacter()
    {
        if (!IsSpectateActive())
            return null;

        return s_Instance.m_TargetCharacter;
    }

    // the sights the spectated player is using, as streamed - not the proxy's own current ones
    static BaseSightsComponent GetSpectatedSights()
    {
        if (!IsSpectateActive())
            return null;

        return s_Instance.ResolveSpectatedSights();
    }

    /*
        Reference FOV to derive optic magnification from, or 0 for "use vanilla". It divides into every
        magnification and then again into the objective edge scale, so a bad one blacks the screen out.
    */
    static float GetSpectatedReferenceFov()
    {
        if (!IsSpectateActive())
            return 0;

        float referenceFov = s_Instance.m_fTargetFocusFov;
        if (referenceFov < MIN_REFERENCE_FOV || referenceFov > MAX_REFERENCE_FOV)
            return 0;

        return referenceFov;
    }

    static bool IsSpectatedScope2D()
    {
        return IsSpectateActive() && (s_Instance.m_iFlags & PS_EFirstPersonStateFlags.SCOPE_2D) != 0;
    }

    // True while spectating first person through an active 3D PiP optic (false for 2D scopes and non-PiP sights).
    static bool IsPipScopeActive()
    {
        if (!IsSpectateActive() || !s_Instance.m_SpectatedSights)
            return false;

        SCR_2DPIPSightsComponent pipSights = SCR_2DPIPSightsComponent.Cast(s_Instance.m_SpectatedSights);
        return pipSights && pipSights.IsPIPEnabled();
    }

    /*
        Sights ADS events reach remote proxies, so every optic in the session would otherwise announce
        itself - including before the streamed reference FOV exists, which poisons the zoom levels it
        caches for good.
    */
    static bool IsDrivenSights(SCR_2DOpticsComponent sights)
    {
        if (!IsSpectateActive())
            return true;

        return sights && s_Instance.m_SpectatedSights == sights;
    }

    /*
        Answered from the player's scopes setting and not from IsPIPEnabled(): PiP only comes up part way
        into the ADS blend, so asking that mid transition hands those frames to the overlay - long enough
        for it to activate and leave its blur standing over the scope.
    */
    static bool IsOverlayTheSightPath()
    {
        if (!IsSpectateActive() || !s_Instance.m_SpectatedSights)
            return false;

        if (!SCR_2DPIPSightsComponent.Cast(s_Instance.m_SpectatedSights))
            return true;

        return IsSpectatedScope2D();
    }

    //------------------------------------------------------------------------------------------------
    /*
        targetPosition comes from the server, which is the only machine that always has the target: our
        network bubble follows our camera, so someone outside it never streams in while we stand
        somewhere else, and with no character to anchor the pose to the camera stays where it spawned.
        Standing on top of them first is what loads them, after which the stream takes over.
    */
    void Start(int targetPlayerId, string targetName, vector targetPosition)
    {
        SCR_EditorManagerEntity editor = SCR_EditorManagerEntity.GetInstance();
        if (editor && editor.IsOpened())
        {
            m_iPendingTargetPlayerId = targetPlayerId;
            m_sPendingTargetName = targetName;
            m_vPendingTargetPosition = targetPosition;

            editor.GetOnClosed().Remove(StartAfterEditorClosed);
            editor.GetOnClosed().Insert(StartAfterEditorClosed);
            editor.Close();
            return;
        }

        CancelPendingStart();

        m_iTargetPlayerId = targetPlayerId;
        m_sTargetName = targetName;
        PS_FirstPersonLog.Write(PS_FirstPersonLog.Watcher(), "start, target " + targetName);

        ResetTargetState();

        if (m_bIsActive)    // /spec to another player while already spectating - keep camera and menu
        {
            MoveCameraTo(targetPosition);
            NotifyStreamReady();
            return;
        }

        m_bIsActive = true;

        if (!AttachCamera())
        {
            m_bIsActive = false;
            return;
        }

        // the optic overlay we compose is laid out by a display vanilla refuses to tick for a watcher with no
        // character, so it is opened for as long as this view runs - see PS_SetSpectatorDriven
        SCR_2DOpticsDisplay.PS_SetSpectatorDriven(true);

        MoveCameraTo(targetPosition);
        NotifyStreamReady();
    }

    protected void NotifyStreamReady()
    {
        if (!m_bIsActive || !m_Camera)
            return;

        PS_FirstPersonSpectatorComponent component = PS_FirstPersonSpectatorComponent.GetLocal();
        if (component)
            component.NotifySpectatorReady(m_iTargetPlayerId);
    }

    protected void StartAfterEditorClosed()
    {
        int targetPlayerId = m_iPendingTargetPlayerId;
        CancelPendingStart();

        if (targetPlayerId != -1)
            Start(targetPlayerId, m_sPendingTargetName, m_vPendingTargetPosition);
    }

    protected void CancelPendingStart()
    {
        m_iPendingTargetPlayerId = -1;

        SCR_EditorManagerEntity editor = SCR_EditorManagerEntity.GetInstance();
        if (editor)
            editor.GetOnClosed().Remove(StartAfterEditorClosed);
    }

    protected void MoveCameraTo(vector targetPosition)
    {
        if (!m_Camera || targetPosition == vector.Zero)
            return;

        vector transform[4];
        m_Camera.GetWorldTransform(transform);
        transform[3] = targetPosition + Vector(0, 1.7, 0);
        m_Camera.SetWorldTransform(transform);
        m_vWorldCameraPosition = transform[3];
    }

    protected void RestoreCameraIfLost()
    {
        if (!m_Camera)
            return;

        SCR_EditorManagerEntity editor = SCR_EditorManagerEntity.GetInstance();
        if (editor && editor.IsOpened())
            return;

        // an open map owns the screen the same way the editor does: do not steal the camera back
        SCR_MapEntity mapEntity = SCR_MapEntity.GetMapInstance();
        if (mapEntity && mapEntity.IsOpen())
            return;

        CameraManager cameraManager = GetGame().GetCameraManager();
        if (cameraManager && cameraManager.CurrentCamera() != m_Camera)
            cameraManager.SetCamera(m_Camera);
    }

    static void StopIfActive()
    {
        if (!IsSpectateActive())
            return;

        PS_FirstPersonSpectatorComponent spectatorComp = PS_FirstPersonSpectatorComponent.GetLocal();
        if (spectatorComp)
            spectatorComp.RequestStopSpectate();

        s_Instance.Stop();
    }

    void Stop()
    {
        CancelPendingStart();

        if (!m_bIsActive)
            return;

        PS_FirstPersonLog.Write(PS_FirstPersonLog.Watcher(), "stop");

        // no more frames are coming to close a mirrored map by their falling edge
        PS_SpectatorMenu spectatorMenu = PS_SpectatorMenu.s_SpectatorMenu;
        if (spectatorMenu)
            spectatorMenu.OnWatchedTargetMapClosed();

        // while IsSpectateActive() still forces the PiP path - once false, HandleSightDeactivation takes
        // the 2D branch and leaves the PiP camera and post process bound
        RestoreTargetCharacter();
        GetGame().OnUserSettingsChangedInvoker().Remove(ClearDof);

        m_bIsActive = false;

        bool ownsSpectator = m_bOwnsSpectator;
        m_bOwnsSpectator = false;

        // whoever came in from a living character goes back to it, one already dead keeps their corpse
        bool backToCharacter = PS_FirstPersonAccess.IsAliveCharacter(SCR_PlayerController.GetLocalControlledEntity());

        if (m_Camera)
        {
            m_Camera.GetOnCameraDeactivate().Remove(ClearDof);
            m_Camera.SetFirstPersonProvider(null);

            if (!ownsSpectator)
                ResumeFreeCamera();
            else if (backToCharacter)
                m_Camera.TrySwitchToControlledEntityCamera();

            m_Camera = null;
        }

        m_iTargetPlayerId = -1;
        m_sTargetName = string.Empty;
        ResetTargetState();

        // handed back after the optic is deactivated: that teardown is vanilla's own, and it needs the
        // display ticking to finish it
        SCR_2DOpticsDisplay.PS_SetSpectatorDriven(false);

        // a spectator we had to start for this is not theirs to keep; deferred because Stop is often
        // reached from the menu that spectator owns, and tearing it down mid close would re-enter
        if (ownsSpectator)
            GetGame().GetCallqueue().Call(LeaveSpectator);
    }

    /*
        Back to the free camera. The stream parked the view in the spectated player's eyes, and that is
        where a watcher wants to go on looking; where the camera was parked before the view is usually on
        the other side of the map. Only the pose is ours to hand back - the zoom and the near plane are
        the camera's to restore, see PS_ManualCameraSpectator::SetFirstPersonProvider.
    */
    protected void ResumeFreeCamera()
    {
        vector transform[4];
        m_Camera.GetWorldTransform(transform);

        // standing in someone's eyes is no place to fly a free camera from
        vector forward = transform[2];
        forward[1] = 0;

        if (forward.Length() > 0.01)
            transform[3] = transform[3] - forward.Normalized() * EXIT_PULLBACK;

        BaseWorld world = GetGame().GetWorld();
        if (world)
        {
            float surfaceY = world.GetSurfaceY(transform[3][0], transform[3][2]);
            if (transform[3][1] < surfaceY + 1.0)
                transform[3][1] = surfaceY + 1.0;
        }

        m_Camera.SetWorldTransform(transform);
        m_Camera.SetDirty(true);

        SCR_MapEntity mapEntity = SCR_MapEntity.GetMapInstance();
        PS_SpectatorMenu spectatorMenu = PS_SpectatorMenu.s_SpectatorMenu;
        bool locked = spectatorMenu && spectatorMenu.IsFirstPersonSpectatorLocked_C();
        m_Camera.SetInputEnabled(!locked && (!mapEntity || !mapEntity.IsOpen()));
    }

    protected void LeaveSpectator()
    {
        PlayerController playerController = GetGame().GetPlayerController();
        if (!playerController)
            return;

        PS_PlayableControllerComponent controller = PS_PlayableControllerComponent.Cast(playerController.FindComponent(PS_PlayableControllerComponent));
        if (!controller)
            return;

        controller.SwitchFromObserver();
    }

    protected void ResetTargetState()
    {
        RestoreTargetCharacter();

        m_sTargetContext = "-";
        m_fTargetFocusFov = 0;
        m_fReticleScale = 0;
        m_fOpticBaseFov = 0;
        m_TargetCharacterId = RplId.Invalid();
        m_ResolvedCharacterId = RplId.Invalid();
        m_iLastSeq = 0;
        m_iLastCameraFrame = 0;
        m_bHasPose = false;
        m_iFlags = 0;
        m_bTargetMapOpen = false;
        m_aSamples.Clear();
        m_Body.Release();
        m_iStatsStart = 0;
        m_StatsRows = null;
    }

    protected void UpdateStats()
    {
        int now = System.GetTickCount();
        if (m_iStatsStart == 0)
        {
            m_iStatsStart = now;
            m_iStatsCameraFrames = m_iCameraFrames;
            return;
        }

        if (now - m_iStatsStart < STATS_MS)
            return;

        float seconds = (now - m_iStatsStart) / 1000.0;
        m_StatsRows = new PS_FirstPersonDebugRows();
        m_StatsRows.Add("Camera", string.Format("%1/s, %2 fps, shown by %3", Math.Round((m_iCameraFrames - m_iStatsCameraFrames) / seconds), Math.Round(System.GetFPS()), GetModeInfo()));
        m_Body.AddStatsRows(m_StatsRows, seconds);
        PS_FirstPersonLog.WriteRows(PS_FirstPersonLog.Watcher(), string.Format("%1 s", Math.Round(seconds)), m_StatsRows);

        m_iStatsStart = now;
        m_iStatsCameraFrames = m_iCameraFrames;
    }

    /*
        There is one spectator camera and the host owns it: PS_PlayableControllerComponent spawns it when a
        player goes to the spectator, and its watchdog keeps re-asserting it. The first person view borrows it
        than adding a second one, so a watcher who is not in the spectator yet is put there first.
    */
    protected bool AttachCamera()
    {
        m_Camera = PS_ManualCameraSpectator.Cast(GetGame().GetCameraManager().CurrentCamera());
        if (!m_Camera)
        {
            PlayerController playerController = GetGame().GetPlayerController();
            if (!playerController)
                return false;

            PS_PlayableControllerComponent controller = PS_PlayableControllerComponent.Cast(playerController.FindComponent(PS_PlayableControllerComponent));
            if (!controller)
                return false;

            controller.SwitchToObserver(playerController.GetControlledEntity());
            m_Camera = PS_ManualCameraSpectator.Cast(GetGame().GetCameraManager().CurrentCamera());
            if (!m_Camera)
            {
                PS_FirstPersonLog.Write(PS_FirstPersonLog.Watcher(), "the spectator camera could not be started", LogLevel.ERROR);
                return false;
            }

            m_bOwnsSpectator = true;
        }

        vector parked[4];
        m_Camera.GetWorldTransform(parked);
        m_vWorldCameraPosition = parked[3];

        m_Camera.SetFirstPersonProvider(this);
        m_Camera.GetOnCameraDeactivate().Insert(ClearDof);
        GetGame().OnUserSettingsChangedInvoker().Insert(ClearDof);
        return true;
    }

    //------------------------------------------------------------------------------------------------
    // Stream input
    //------------------------------------------------------------------------------------------------
    // fromPlayerId: after a switch the previous target's frames are still arriving, and one of them would
    // leave m_iLastSeq at a count the new target never reaches
    void OnCameraFrame(int fromPlayerId, vector position, vector angles, float fov, int flags, int seq)
    {
        if (!m_bIsActive || fromPlayerId != m_iTargetPlayerId)
            return;

        if (seq <= m_iLastSeq)  // unreliable channel: drop reordered and duplicated packets
            return;

        m_iLastSeq = seq;
        m_iCameraFrames++;
        m_iLastCameraFrame = System.GetTickCount();

        PS_FirstPersonPoseSample sample = new PS_FirstPersonPoseSample();
        sample.m_fLocalTime = GetGame().GetWorld().GetWorldTime();
        sample.m_vPosition = position;
        sample.m_vAngles = angles;
        sample.m_fFov = fov;
        sample.m_iFlags = flags;

        m_aSamples.Insert(sample);
        while (m_aSamples.Count() > MAX_SAMPLES)
            m_aSamples.RemoveOrdered(0);
    }

    void OnInfo(int fromPlayerId, string context, RplId characterId, float focusFov, float reticleScale, float opticBaseFov)
    {
        if (!m_bIsActive || fromPlayerId != m_iTargetPlayerId)
            return;

        m_sTargetContext = context;
        if (m_sTargetContext.IsEmpty())
            m_sTargetContext = "-";

        m_TargetCharacterId = characterId;
        m_fTargetFocusFov = focusFov;
        m_fReticleScale = reticleScale;
        m_fOpticBaseFov = opticBaseFov;
    }

    void OnBodySchema(int fromPlayerId, PS_FirstPersonSchemaPart part)
    {
        if (m_bIsActive && fromPlayerId == m_iTargetPlayerId)
            m_Body.OnSchemaPart(part);
    }

    void OnBodyFrame(int fromPlayerId, int epoch, int seq, int part, int parts, array<int> data)
    {
        if (m_bIsActive && fromPlayerId == m_iTargetPlayerId && data)
            m_Body.OnFramePart(epoch, seq, part, parts, data);
    }

    bool IsBodyShown()
    {
        return m_Body.IsShown();
    }

    // Runs off the presented flags, the one place both stream paths (body frames and camera samples)
    // converge: while the body is sending, camera frames do not arrive at all. Edge-triggered, so a
    // map the watcher opened or closed by hand is left alone until the target toggles theirs again.
    protected void UpdateTargetMapMirror()
    {
        bool targetMapOpen = (m_iFlags & PS_EFirstPersonStateFlags.MAP_OPEN) != 0;
        if (targetMapOpen == m_bTargetMapOpen)
            return;

        m_bTargetMapOpen = targetMapOpen;
        PS_SpectatorMenu spectatorMenu = PS_SpectatorMenu.s_SpectatorMenu;
        if (!spectatorMenu)
            return;

        if (targetMapOpen)
            spectatorMenu.OnWatchedTargetMapOpened();
        else
            spectatorMenu.OnWatchedTargetMapClosed();
    }

    //------------------------------------------------------------------------------------------------
    // Camera evaluation, driven by PS_ManualCameraSpectator::EOnFrame
    //------------------------------------------------------------------------------------------------
    bool EvaluateCamera(float timeSlice, out vector transform[4], out float fov)
    {
        ResolveTargetCharacter();   // the pose is rebuilt against it, so it has to be current first
        UpdateStats();

        if (IsCameraStreamNewer() && m_Body.IsShown())
            PS_FirstPersonLog.Write(PS_FirstPersonLog.Watcher(), "body paused - camera stream is back");

        if (m_TargetCharacter && !IsCameraStreamNewer() && m_Body.Present(m_TargetCharacter, timeSlice, transform, fov))
        {
            // samples from before the body would be a pose from the past, should it fail
            m_aSamples.Clear();
            m_bHasPose = false;
            m_iFlags = m_Body.GetPresentedFlags();
            UpdateTargetMapMirror();
            m_vWorldCameraPosition = transform[3];
            m_fFov = fov;
            return true;
        }

        PauseBody();
        float renderTime = GetGame().GetWorld().GetWorldTime() - INTERP_DELAY_MS;
        PruneSamples(renderTime);
        if (!m_aSamples.IsEmpty())
            SamplePose(renderTime);

        if (!m_bHasPose)
            return false;   // nothing to show, the camera stays where it is

        return WritePose(transform, fov);
    }

    // the body part the camera rides on, or null to place the camera in world space
    IEntity GetCameraParent(out vector local[4])
    {
        return m_Body.GetPresentedCameraParent(local);
    }

    // the spectated player's own near plane while the body is up, else 0 for the camera's default
    float GetCameraNearPlane()
    {
        return m_Body.GetPresentedNearPlane();
    }

    // the sender streams the camera only while no body frames go out, so this switches without waiting
    // for the body to go stale
    protected bool IsCameraStreamNewer()
    {
        return m_iLastCameraFrame > m_Body.GetLastArrival();
    }

    // the sender's own sight picture for the frame on screen, or null - see PS_FirstPersonOptic
    static array<float> GetBodyOptic(int kind)
    {
        if (!IsSpectateActive())
            return null;

        return s_Instance.m_Body.GetPresentedOptic(kind);
    }

    /*
        Move the PiP camera and texture onto the body and show what the sender's sight showed; vanilla's
        own update stands down while they are there. With no PiP to present, everything goes back.
    */
    protected void PresentBodyPip(float timeSlice)
    {
        SCR_2DPIPSightsComponent pipSights = SCR_2DPIPSightsComponent.Cast(m_SpectatedSights);
        array<float> values = m_Body.GetPresentedOptic(PS_FirstPersonOptic.PIP);
        IEntity sightPart = m_Body.GetPresentedSightPart();

        if (!pipSights || !values || !sightPart || !pipSights.IsPIPEnabled())
        {
            ReleaseBodyPip();
            return;
        }

        pipSights.PS_PresentOnBody(m_Body, sightPart, values, timeSlice);
        m_Body.SetPipCamera(pipSights.GetPIPCameraIndex());
    }

    // the PiP camera hangs off the body while it shows on it: handed back to its sight, unmasked
    protected void ReleaseBodyPip()
    {
        SCR_2DPIPSightsComponent pipSights = SCR_2DPIPSightsComponent.Cast(m_SpectatedSights);
        if (pipSights)
            pipSights.PS_ReleaseBody();

        m_Body.SetPipCamera(-1);
    }

    // the PiP camera can be hanging off the body, so it is handed back first
    protected void PauseBody()
    {
        ReleaseBodyPip();
        m_Body.Pause();
    }

    protected void SamplePose(float renderTime)
    {
        PS_FirstPersonPoseSample prev = m_aSamples[0];
        PS_FirstPersonPoseSample next;

        for (int i = 1, count = m_aSamples.Count(); i < count; i++)
        {
            PS_FirstPersonPoseSample sample = m_aSamples[i];
            if (sample.m_fLocalTime <= renderTime)
            {
                prev = sample;
                continue;
            }

            next = sample;
            break;
        }

        float t;
        if (!next)
        {
            next = prev;    // buffer ran dry, hold the newest pose rather than extrapolate
        }
        else
        {
            float span = next.m_fLocalTime - prev.m_fLocalTime;
            if (span > 0)
                t = Math.Clamp((renderTime - prev.m_fLocalTime) / span, 0, 1);

            if ((prev.m_iFlags & SPACE_MASK) != (next.m_iFlags & SPACE_MASK))
                t = 1;
        }

        m_vPosePosition = vector.Lerp(prev.m_vPosition, next.m_vPosition, t);
        m_vPoseAngles = LerpAngles(prev.m_vAngles, next.m_vAngles, t);
        m_fFov = Math.Lerp(prev.m_fFov, next.m_fFov, t);
        m_iFlags = next.m_iFlags;
        UpdateTargetMapMirror();
        m_bHasPose = true;
    }

    protected bool WritePose(out vector transform[4], out float fov)
    {
        vector localTransform[4];
        Math3D.AnglesToMatrix(m_vPoseAngles, localTransform);
        localTransform[3] = m_vPosePosition;

        if ((m_iFlags & PS_EFirstPersonStateFlags.WORLD_SPACE) != 0)
        {
            Math3D.MatrixCopy(localTransform, transform);
        }
        else
        {
            bool relativeToHand = (m_iFlags & PS_EFirstPersonStateFlags.RELATIVE_TO_HAND) != 0;

            vector anchorTransform[4];
            if (!PS_FirstPersonSpectatorComponent.GetCameraAnchorTransform(m_TargetCharacter, relativeToHand, anchorTransform))
                return false;   // target not streamed in yet, leave the camera where it is

            Math3D.MatrixMultiply4(anchorTransform, localTransform, transform);
        }

        m_vWorldCameraPosition = transform[3];
        fov = m_fFov;
        return true;
    }

    protected void PruneSamples(float renderTime)
    {
        while (m_aSamples.Count() > 2 && m_aSamples[1].m_fLocalTime <= renderTime)
            m_aSamples.RemoveOrdered(0);
    }

    protected vector LerpAngles(vector from, vector to, float t)
    {
        return Vector(LerpAngle(from[0], to[0], t), LerpAngle(from[1], to[1], t), LerpAngle(from[2], to[2], t));
    }

    // not SCR_Math.LerpAngle: that wraps its result into 0..360, and a pitch or roll crossing zero then
    // comes back as 359.x, which AnglesToMatrix does not read as the small negative angle it was
    protected float LerpAngle(float from, float to, float t)
    {
        float delta = to - from;
        while (delta > 180)
            delta -= 360;
        while (delta < -180)
            delta += 360;

        return from + delta * t;
    }

    //------------------------------------------------------------------------------------------------
    // Per frame upkeep
    //------------------------------------------------------------------------------------------------
    // driven by the camera, so it keeps running with another menu (pause, map, ...) stacked on top
    void OnCameraPostFrame(float timeSlice)
    {
        if (!m_bIsActive)
            return;

        RestoreCameraIfLost();
        UpdateHeadVisibility();
        UpdateSpectatedSights(timeSlice);
    }

    // the id arrives at 4 Hz, so only look it up on a change or while the last lookup came back empty
    protected void ResolveTargetCharacter()
    {
        if (m_TargetCharacter && m_TargetCharacterId == m_ResolvedCharacterId)
            return;

        SCR_ChimeraCharacter character;
        if (m_TargetCharacterId != RplId.Invalid())
            character = PS_FirstPersonAccess.GetCharacterEntity(m_TargetCharacterId);

        m_ResolvedCharacterId = m_TargetCharacterId;

        if (character == m_TargetCharacter)
            return;

        RestoreTargetCharacter();
        m_TargetCharacter = character;

        if (character)
            m_TargetCameraHandler = SCR_CharacterCameraHandlerComponent.Cast(character.FindComponent(SCR_CharacterCameraHandlerComponent));
    }

    // a remote character never fades its own face out, and the camera sits inside the skull
    protected void UpdateHeadVisibility()
    {
        if (!m_TargetCharacter || !HasSignal())
            return;

        SetHeadFadeCameraPosition(m_vWorldCameraPosition);
    }

    protected void SetHeadFadeCameraPosition(vector cameraPosition)
    {
        if (m_TargetCameraHandler)
            m_TargetCameraHandler.UpdateHeadVisibility(cameraPosition);
    }

    /*
        Scripted optics build the 2D overlay or the PiP pipeline and do not tick on remote proxies, so
        neither ever starts here - run the vanilla lifecycle by hand. Iron sights are part of the weapon
        model and need nothing. While this holds a component it is also the only one allowed to run that
        lifecycle, see IsDrivenSights.

        The weapon ADS flag already carries that lifecycle into the sights, so the direct call is only for
        a sight with no weapon behind it - the binoculars gadget, or a turret whose weapon does not resolve.
        Doing both ran every optic's activation twice, and RHS_2DSightsComponentV2 dereferences on the
        second teardown what the first one cleared.
    */
    protected void UpdateSpectatedSights(float timeSlice)
    {
        // zoom levels are cached on activation, so raising the optic before the reference FOV arrives
        // bakes in the wrong magnification; only activation is suppressed, teardown must stay reachable
        bool canActivate = GetSpectatedReferenceFov() > 0;

        SCR_2DOpticsComponent sights;
        if (canActivate && (m_iFlags & PS_EFirstPersonStateFlags.BINOCULARS) != 0)
        {
            sights = PS_FirstPersonSpectatorComponent.GetBinocularOptics(m_TargetCharacter);
        }
        else if (canActivate && (m_iFlags & PS_EFirstPersonStateFlags.ADS) != 0)
        {
            SelectSpectatedSights();
            sights = SCR_2DSightsComponent.Cast(ResolveSpectatedSights());
        }

        if (m_SpectatedSights != sights)
        {
            DeactivateSpectatedSights();

            // assigned first: the lifecycle calls below are only let through for the driven component
            m_SpectatedSights = sights;
            if (m_SpectatedSights)
            {
                SyncSpectatedOptic(timeSlice);      // activation caches both values
                m_SpectatedSights.OnSightADSActivated();
            }
        }

        if (m_SpectatedSights)
        {
            SyncSpectatedOptic(timeSlice);
            m_SpectatedSights.PS_SpectatorPostFrame(m_SpectatedSights.GetOwner(), timeSlice);
        }

        PresentBodyPip(timeSlice);

        UpdateSpectatedWeaponADS();
        UpdateSpectatedTurretMuzzle();

        BaseSightsComponent adsSight;
        if ((m_iFlags & PS_EFirstPersonStateFlags.ADS) != 0)
            adsSight = ResolveSpectatedSights();

        m_Body.PresentCollimator(adsSight);
        UpdateDof(adsSight);
    }

    /*
        Vanilla's near DoF on the spectator camera: in any sights but a PiP scope, and outside the sights
        while the player has it (NEAR_DOF). Taken with the watcher's own DoF settings.
    */
    protected void UpdateDof(BaseSightsComponent sights)
    {
        CameraManager manager = GetGame().GetCameraManager();
        if (!m_Camera || !manager || manager.CurrentCamera() != m_Camera)
            return;

        SightsComponent sight = SightsComponent.Cast(sights);
        SCR_2DPIPSightsComponent pip = SCR_2DPIPSightsComponent.Cast(sights);
        if (pip && pip.IsPIPEnabled())
            sight = null;

        bool outsideSights = (m_iFlags & PS_EFirstPersonStateFlags.ADS) == 0 && (m_iFlags & PS_EFirstPersonStateFlags.NEAR_DOF) != 0;
        int cameraIndex = m_Camera.GetCameraIndex();
        if (sight == m_DofSight && outsideSights == m_bDofOutsideSights && cameraIndex == m_iDofCamera)
        {
            if (m_Dof)
                m_Dof.PS_SetNearDofValues(m_DofType, m_iDofFocusDistance);
            return;
        }

        ClearDof();
        if ((!sight && !outsideSights) || cameraIndex < 0)
            return;

        m_DofSight = sight;
        m_bDofOutsideSights = outsideSights;
        m_iDofCamera = cameraIndex;

        BaseContainer videoSettings = GetGame().GetGameUserSettings().GetModule("SCR_VideoSettings");
        if (!videoSettings)
            return;

        bool nearDof;
        int dofType;
        videoSettings.Get("m_bNearDofEffect", nearDof);
        videoSettings.Get("m_iDofType", dofType);
        if (!nearDof || (dofType != DepthOfFieldTypes.SIMPLE && dofType != DepthOfFieldTypes.BOKEH))
            return;

        m_iDofFocusDistance = -1;
        bool forceSimple;
        if (sight)
            sight.GetDOFRelatedPrefabData(m_iDofFocusDistance, forceSimple);

        // as vanilla: a sight forcing simple DoF gets its focus scale 1 (SCR_DepthOfFieldEffect::GetDOFType)
        if (forceSimple)
            m_iDofFocusDistance = 1;

        if (forceSimple || dofType == DepthOfFieldTypes.SIMPLE)
            m_DofType = DepthOfFieldTypes.SIMPLE;
        else
            m_DofType = DepthOfFieldTypes.BOKEH;

        m_Dof = SCR_DepthOfFieldEffect.PS_GetSpectatorEffect();
        if (m_Dof)
            m_Dof.PS_BindSpectatorDof(m_Camera, cameraIndex, m_DofType, m_iDofFocusDistance);
    }

    protected void ClearDof()
    {
        if (m_Dof && m_Camera)
            m_Dof.PS_UnbindSpectatorDof(m_Camera, m_iDofCamera);

        m_Dof = null;
        m_DofSight = null;
        m_bDofOutsideSights = false;
        m_iDofCamera = -1;
    }

    /*
        A collimator reticle exists only while "ADS is active for a weapon sight", see
        BaseCollimatorSightsComponent::IsSightActive, and nothing forces one on directly. The flag is local
        state raised by the aiming camera, which does not exist for a character we do not control.
    */
    protected void UpdateSpectatedWeaponADS()
    {
        BaseWeaponComponent weapon;
        if ((m_iFlags & PS_EFirstPersonStateFlags.ADS) != 0)
        {
            BaseWeaponManagerComponent weaponManager = PS_FirstPersonSpectatorComponent.GetActiveWeaponManager(m_TargetCharacter);

            // a scripted optic is driven by UpdateSpectatedSights; raising its weapon as well breaks RHS optics
            if (weaponManager && !SCR_2DOpticsComponent.Cast(weaponManager.GetCurrentSights()))
                weapon = weaponManager.GetCurrentWeapon();
        }

        if (weapon != m_ADSWeapon)
        {
            ClearSpectatedWeaponADS();

            // a weapon that already reports ADS was not raised by us, so it is not ours to lower
            if (weapon && !weapon.IsSightADSActive())
            {
                weapon.SightADSActivated();
                m_ADSWeapon = weapon;
            }
        }
    }

    /*
        CharacterCameraADSVehicle hides the turret's "noscope" muzzle smoke from a gunner in the sights. That
        camera exists only for the player, so the spectator does the same, and undoes it when ADS ends.
    */
    protected void UpdateSpectatedTurretMuzzle()
    {
        TurretControllerComponent turretController;
        if ((m_iFlags & PS_EFirstPersonStateFlags.ADS) != 0)
            turretController = PS_FirstPersonSpectatorComponent.GetTurretController(m_TargetCharacter);

        if (turretController == m_ScopedTurret)
            return;

        ClearSpectatedTurretMuzzle();
        if (turretController)
        {
            SCR_OptimizedMuzzleEffectComponent.OptimizeMuzzleEffect(true, turretController);
            m_ScopedTurret = turretController;
        }
    }

    protected void ClearSpectatedTurretMuzzle()
    {
        if (m_ScopedTurret)
            SCR_OptimizedMuzzleEffectComponent.OptimizeMuzzleEffect(false, m_ScopedTurret);

        m_ScopedTurret = null;
    }

    protected void ClearSpectatedWeaponADS()
    {
        if (!m_ADSWeapon)
            return;

        if (m_ADSWeapon.IsSightADSActive())
            m_ADSWeapon.SightADSDeactivated();

        m_ADSWeapon = null;
    }

    /*
        The base FOV every widget is sized from and the zoom step, neither of which a spectated optic can
        work out for itself. Every frame, because both are cached the moment they are read.
    */
    protected void SyncSpectatedOptic(float timeSlice)
    {
        m_SpectatedSights.PS_SyncBaseFov(m_fOpticBaseFov);

        SCR_BaseVariableSightsFOVInfo zoomInfo = PS_FirstPersonSpectatorComponent.GetZoomInfo(m_SpectatedSights);
        if (!zoomInfo)
            return;

        zoomInfo.PS_SetIndex(PS_FirstPersonSpectatorComponent.UnpackIndex(m_iFlags, PS_FirstPersonSpectatorComponent.ZOOM_INDEX_SHIFT));
        zoomInfo.PS_Update(m_SpectatedSights.GetOwner(), m_SpectatedSights, timeSlice);
    }

    protected BaseSightsComponent ResolveSpectatedSights()
    {
        if (!m_TargetCharacter)
            return null;

        int sightsIndex = PS_FirstPersonSpectatorComponent.UnpackIndex(m_iFlags, PS_FirstPersonSpectatorComponent.SIGHTS_INDEX_SHIFT);

        /*
            A turret's index names the station's sights on the turret: GetSightsAt() returns a component that
            is not the one looked through. The proxy's current sights are only a fallback, stuck on the default.
        */
        TurretControllerComponent turretController = PS_FirstPersonSpectatorComponent.GetTurretController(m_TargetCharacter);
        if (turretController)
        {
            BaseSightsComponent station = PS_FirstPersonSpectatorComponent.GetTurretSightsAt(turretController, sightsIndex);
            if (station)
                return station;

            return turretController.GetCurrentSights();
        }

        if (sightsIndex < 0)
            return null;

        BaseWeaponManagerComponent weaponManager = PS_FirstPersonSpectatorComponent.GetActiveWeaponManager(m_TargetCharacter);
        if (!weaponManager)
            return null;

        BaseWeaponComponent weapon = weaponManager.GetCurrentWeapon();
        if (!weapon || !weapon.HasSightsAt(sightsIndex))
            return null;

        // through the index rather than GetCurrentSights(), which names whatever the proxy defaulted to
        return weapon.GetSightsAt(sightsIndex);
    }

    /*
        The animation system aligns the aiming pose to whichever sights are current, so a weapon left on
        its default holds an optic's auxiliary iron sight aligned to the optic. Deliberately writes to an
        entity we do not own; on a listen server this machine is that weapon's authority.
    */
    protected void SelectSpectatedSights()
    {
        if (!m_TargetCharacter || PS_FirstPersonSpectatorComponent.GetTurretController(m_TargetCharacter))
            return;

        int sightsIndex = PS_FirstPersonSpectatorComponent.UnpackIndex(m_iFlags, PS_FirstPersonSpectatorComponent.SIGHTS_INDEX_SHIFT);
        if (sightsIndex < 0)
            return;

        BaseWeaponManagerComponent weaponManager = PS_FirstPersonSpectatorComponent.GetActiveWeaponManager(m_TargetCharacter);
        if (!weaponManager || weaponManager.GetCurrentSightsIndex() == sightsIndex)
            return;

        BaseWeaponComponent weapon = weaponManager.GetCurrentWeapon();
        if (weapon && weapon.HasSightsAt(sightsIndex) && weapon.CanSetSights(sightsIndex))
            weapon.SetSights(sightsIndex);
    }

    protected void DeactivateSpectatedSights()
    {
        if (!m_SpectatedSights)
            return;

        ReleaseBodyPip();
        m_SpectatedSights.OnSightADSDeactivated();

        // it only reaches SetPIPEnabled(false) through branches that assume a local player, and left
        // enabled it keeps a post process and a render target widget alive across a weapon switch
        SCR_2DPIPSightsComponent pipSights = SCR_2DPIPSightsComponent.Cast(m_SpectatedSights);
        if (pipSights && pipSights.IsPIPEnabled())
            pipSights.SetPIPEnabled(false);

        m_SpectatedSights = null;
    }

    protected void RestoreTargetCharacter()
    {
        ClearDof();
        PauseBody();
        DeactivateSpectatedSights();
        ClearSpectatedWeaponADS();
        ClearSpectatedTurretMuzzle();

        if (!m_TargetCharacter)
            return;

        SetHeadFadeCameraPosition(m_TargetCharacter.GetOrigin() + Vector(0, HEAD_FADE_RESTORE_DIST, 0));
        m_TargetCharacter = null;
        m_TargetCameraHandler = null;
    }
}
