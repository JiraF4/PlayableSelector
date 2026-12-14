/*
    Watcher side of the first-person spectator: plays the stream on the body (PS_FirstPersonBodyParts) and puts the
    camera and the optics on it.

    On foot the body hangs under the weapon carrying both cameras, in local matrices; without one the camera
    stays on the body. In a vehicle (a hosted frame) the body rides on a real entity: the seat's vehicle,
    or in a turret station the hull (the real turret while it stands, see TURRET_STILL_FRAMES), with the
    turret's branch in the body (PS_FirstPersonSchema::GetScene). The hull stays real, and so do its damage
    and crew.
*/

//------------------------------------------------------------------------------------------------
// Watcher: rebuild and pose the body
//------------------------------------------------------------------------------------------------
class PS_FirstPersonBody
{
    // the delay is one source frame plus the worst recent lateness, so it is only as long as the link needs
    protected static const float PLAYBACK_MIN_DELAY_MS = 40;
    protected static const float PLAYBACK_MAX_DELAY_MS = 200;
    protected static const float PLAYBACK_DELAY_MARGIN_MS = 33;     // two render frames: frames are taken in once per frame
    protected static const int STALE_MS = 300;
    protected static const int STALE_SCHEMA_MS = 1000;
    protected static const float PRESENTATION_REBASE_DISTANCE = 128;
    protected static const float PLAYBACK_SNAP_MS = 200;            // further off than this, jump
    protected static const float PLAYBACK_GAIN = 0.004;             // 10 ms behind plays 4% faster
    protected static const float PLAYBACK_MAX_CORRECTION = 0.1;

    protected ref PS_FirstPersonStream m_Stream = new PS_FirstPersonStream();
    protected ref PS_FirstPersonBodyParts m_Parts = new PS_FirstPersonBodyParts();
    protected ref PS_FirstPersonSourceHider m_Hider = new PS_FirstPersonSourceHider();
    protected float m_fPlayTime;

    protected bool m_bStalled;

    // counted while presenting, taken by the view's stats window, see AddStatsRows
    protected int m_iStatPresents;
    protected int m_iStatStalls;
    protected float m_fStatDryMs;           // time spent past the newest frame, holding it
    protected float m_fStatDryRunMs;
    protected float m_fStatDryMaxMs;
    protected float m_fStatDelaySum;
    protected float m_fStatDelayMax;
    protected float m_fStatLatenessSum;

    // diagnostics: script time in ms of GetTickCount, summed over calls
    protected int m_iStatPresentMs;
    protected int m_iStatPresentMax;
    protected int m_iStatBonesMs;           // of present: posing bones, local and model space apart
    protected int m_iStatModelBonesMs;
    protected int m_iStatUpdateMs;          // of present: PS_FirstPersonBodyParts::UpdateParts
    protected int m_iStatBones;             // bones posed, summed over presents
    protected int m_iStatModelBones;
    protected int m_iStatRebuildMs;
    protected int m_iStatRebuildMax;
    protected int m_iStatRebuilds;
    protected int m_iStatFrameGapMax;       // longest between two Present calls: the game's own hitches
    protected int m_iLastPresentCall;

    // the hull bone offset to put the real turret on the body's, see AlignRealTurret
    protected IEntity m_AlignedHost;
    protected int m_iAlignedBone = -1;
    protected vector m_aAlignedOffset[4];
    protected bool m_bAlignedThisFrame;
    protected bool m_bAlignKeptThisFrame;   // the real turret already stood where the body's is

    /*
        The body rides on the real turret only once that has stood this many frames: turning, the real
        turret is drawn a little off where it was put, and the picture jerked.
    */
    protected static const int TURRET_STILL_FRAMES = 10;
    protected int m_iTurretStillFrames;

    protected int m_iRenderAnchor = -1;
    protected IEntity m_RenderAnchorParent;
    protected int m_iRenderAnchorPivot = -1;
    protected vector m_aPoseBodyInPresentation[4];
    protected vector m_aPoseAnchorLocal[4];
    protected vector m_PresentationOrigin;
    protected bool m_bIsShown;

    // the real entity the body's root rides on in a hosted frame, see AttachBodyToHost
    protected IEntity m_BodyHost;

    // last presented eye, relative to the anchor node
    protected int m_iPresentedAnchor;
    protected IEntity m_PresentedCameraParent;  // the part the camera hangs on
    protected vector m_aPresentedEye[4];    // the camera's local transform on its parent
    protected float m_fPresentedNearPlane;
    protected int m_iPresentedFlags;
    protected int m_iPresentedOptic;
    protected int m_iPresentedSightNode = -1;
    protected ref array<float> m_aPresentedOptic = {};

    protected ParametricMaterialInstanceComponent m_ActiveCollimatorMaterial;
    protected SCR_CollimatorControllerComponent m_ActiveCollimator;

    // the sight part kept out of the PiP camera, and its mask from before
    protected IEntity m_PipMaskedPart;
    protected int m_iPipMaskedIndex = -1;
    protected int m_iPipMaskedPrevious;

    bool IsShown()
    {
        return m_bIsShown;
    }

    // the sender's PS_EFirstPersonStateFlags for the frame presented last
    int GetPresentedFlags()
    {
        return m_iPresentedFlags;
    }

    // tick count of the newest frame
    int GetLastArrival()
    {
        return m_Stream.m_iLastArrival;
    }

    // why the body is not shown, empty while it is
    string GetFailure()
    {
        return m_sFailure;
    }

    PS_FirstPersonDebugRows GetDebugRows()
    {
        PS_FirstPersonDebugRows rows = new PS_FirstPersonDebugRows();
        if (!m_Stream.m_Schema)
        {
            rows.Add("Schema", "none yet");
            return rows;
        }

        rows.Add("Schema", string.Format("epoch %1, %2 parts", m_Stream.m_iEpoch, m_Parts.m_aRigs.Count()));
        rows.Add("Buffer", string.Format("%1 frames, newest %2 ms ago, delay now %3 (period %4, late %5)", m_Stream.m_aFrames.Count(), System.GetTickCount() - m_Stream.m_iLastArrival,
            Math.Round(GetPlaybackDelay()), Math.Round(m_Stream.m_fFramePeriod), Math.Round(m_Stream.m_fLateness)));
        rows.Add("Errors", string.Format("undecodable %1, wrong baseline %2", m_Stream.m_iDecodeFailures, m_Stream.m_iChecksumFailures));
        return rows;
    }

    //------------------------------------------------------------------------------------------------
    void OnSchemaPart(PS_FirstPersonSchemaPart part)
    {
        m_Stream.OnSchemaPart(part);
    }

    void OnFramePart(int epoch, int seq, int part, int parts, array<int> data)
    {
        m_Stream.OnFramePart(epoch, seq, part, parts, data);
    }

    //------------------------------------------------------------------------------------------------
    /*
        Poses the body for this frame and hands back where the camera goes, so both are written in one
        call (PS_ManualCameraSpectator::EOnFrame) and rendered as they are.
    */
    protected static const float MAX_CORRECTION_M = 0.05;
    protected static const float MAX_CORRECTION_TRACE = 2.997;     // 1 + 2cos(3 deg)

    protected static bool IsSmallCorrection(vector from[4], vector to[4])
    {
        if (vector.DistanceSq(from[3], to[3]) > MAX_CORRECTION_M * MAX_CORRECTION_M)
            return false;

        float trace = vector.Dot(from[0], to[0]) + vector.Dot(from[1], to[1]) + vector.Dot(from[2], to[2]);
        return trace > MAX_CORRECTION_TRACE;
    }

    // logged once per change, to tell a weapon switch's hitch apart: stream gap, rebuild or failure
    protected string m_sFailure;
    protected int m_iPresentedEyeSight = -1;        // the node the eye came against
    protected int m_iSkippedCorrectionEpoch = -1;   // warned once per schema, not every frame
    protected vector m_aPresentedSightInAnchor[4];

    protected bool Fail(string reason)
    {
        if (reason != m_sFailure)
            PS_FirstPersonLog.Write(PS_FirstPersonLog.Watcher(), string.Format("not presenting (%1) epoch %2 pending %3 incoming %4 age %5", reason, m_Stream.m_iEpoch, m_Stream.m_iPendingEpoch, m_Stream.GetIncomingEpoch(), System.GetTickCount() - m_Stream.m_iLastArrival), LogLevel.WARNING);

        m_sFailure = reason;
        return false;
    }

    bool Present(ChimeraCharacter target, float timeSlice, out vector camera[4], out float fov)
    {
        int start = System.GetTickCount();
        if (m_iLastPresentCall != 0 && start - m_iLastPresentCall > m_iStatFrameGapMax)
            m_iStatFrameGapMax = start - m_iLastPresentCall;

        m_iLastPresentCall = start;
        bool isPresented = PresentPose(target, timeSlice, camera, fov);
        int spent = System.GetTickCount() - start;
        m_iStatPresentMs += spent;
        if (spent > m_iStatPresentMax)
            m_iStatPresentMax = spent;

        return isPresented;
    }

    protected bool PresentPose(ChimeraCharacter target, float timeSlice, out vector camera[4], out float fov)
    {
        if (!target || !m_Stream.m_Schema || m_Stream.m_aFrames.IsEmpty())
            return Fail("no target, schema or frames");

        int now = System.GetTickCount();
        // across an equipment change the old pose is held while the new schema's first frame comes in
        int staleMs = STALE_MS;
        if (m_Stream.IsSchemaComing(now, STALE_MS))
            staleMs = STALE_SCHEMA_MS;

        if (now - m_Stream.m_iLastArrival > staleMs)
            return Fail("stream stale");

        float playTime = AdvancePlayTime(now, timeSlice);
        while (m_Stream.m_aFrames.Count() > 2 && m_Stream.m_aFrames[1].m_iTime <= playTime)
            m_Stream.m_aFrames.RemoveOrdered(0);

        PS_FirstPersonFrame a = m_Stream.m_aFrames[0];
        PS_FirstPersonFrame b = a;
        if (m_Stream.m_aFrames.Count() > 1)
            b = m_Stream.m_aFrames[1];

        // ran dry: hold the newest pose rather than extrapolate
        bool stalled = playTime > b.m_iTime;
        if (stalled && !m_bStalled)
            m_iStatStalls++;

        m_bStalled = stalled;
        CountPlayback(timeSlice, stalled);

        float t = 0;
        if (b != a)
        {
            if (playTime >= b.m_iTime)
                t = 1;
            else if (playTime > a.m_iTime)
                t = (playTime - a.m_iTime) / (b.m_iTime - a.m_iTime);
        }

        // the eye or the root was expressed against different things, which do not blend
        if (a.m_iAnchor != b.m_iAnchor || a.m_bHosted != b.m_bHosted || a.m_bTurretScene != b.m_bTurretScene)
            t = 1;

        /*
            Across one delta what it left alone blends as usual; what it dropped, added or moved is where b
            has it. Across more than one delta, or with the sight on or under such a node, the frame steps to
            b: the sight's streamed place would blend while the weapon does not.
        */
        bool isCrossing = a.m_iEpoch != b.m_iEpoch;
        if (isCrossing && (a.m_iEpoch != m_Stream.m_iTouchedFrom || b.m_iEpoch != m_Stream.m_iTouchedTo || m_Stream.IsUnderTouched(b.m_iAnchor)))
            t = 1;

        PS_FirstPersonFrame current = a;
        if (t >= 1)
            current = b;

        // whose body is posed: b's when crossing to the next schema
        PS_FirstPersonFrame shape = current;
        if (isCrossing)
            shape = b;

        if (m_Parts.m_iBuiltEpoch >= 0 && !m_Parts.AreRigsValid())
            ReleaseBody();

        // kept frames of an older schema play on the body built for it, see PS_FirstPersonStream::KeepFrames
        bool isBuiltForFrame = m_Parts.m_iBuiltEpoch >= shape.m_iEpoch && m_Parts.m_iBuiltLineage == m_Stream.m_Schema.m_iLineage;
        if (m_Parts.m_iBuiltEpoch != m_Stream.m_iEpoch && (m_Parts.m_iBuiltEpoch < 0 || !isBuiltForFrame))
        {
            int rebuildStart = System.GetTickCount();
            PresentCollimator(null);
            RestorePoseHierarchy();
            if (m_Parts.m_aRigs.IsEmpty())
                m_PresentationOrigin = target.GetOrigin();

            // a delta on what is built only adds to it; another lineage is a new full schema
            bool isBuilt = false;
            if (!m_Parts.m_aRigs.IsEmpty() && m_Parts.m_iBuiltLineage == m_Stream.m_Schema.m_iLineage && m_Parts.m_aRigs.Count() <= m_Stream.m_Schema.m_aNodes.Count())
                isBuilt = m_Parts.ReconcileBody(target, m_Stream.m_Schema, m_Stream.m_iEpoch);

            if (!isBuilt)
                isBuilt = m_Parts.BuildBody(target, m_Stream.m_Schema, m_Stream.m_iEpoch);

            int rebuildSpent = System.GetTickCount() - rebuildStart;
            m_iStatRebuilds++;
            m_iStatRebuildMs += rebuildSpent;
            if (rebuildSpent > m_iStatRebuildMax)
                m_iStatRebuildMax = rebuildSpent;

            if (!isBuilt)
            {
                ReleaseBody();
                return Fail("build failed");
            }
        }

        RestorePoseHierarchy();

        // the real hierarchy the body stands in for, found again here the way the sender found it
        IEntity scene = target;
        if (current.m_bTurretScene)
        {
            scene = PS_FirstPersonSchema.GetScene(target);
            if (scene == target)
                return Fail("proxy not in the turret yet");
        }

        // a hosted frame's root is local to the real entity the scene sits on
        IEntity host;
        if (current.m_bHosted)
        {
            host = scene.GetParent();
            if (!host)
                return Fail("proxy not seated yet");
        }

        vector root[4];
        bool onRealTurret;
        if (host)
        {
            PS_FirstPersonWire.Blend(a, b, PS_FirstPersonWire.FRAME_ROOT, t, root);

            /*
                In a turret the real turret is aligned onto the body's first. Once it stands the body
                hangs on it, in one hierarchy with the crew on it: on the hull beside it, the body and
                the camera shook against them. Turning, it stays on the hull, see TURRET_STILL_FRAMES.
            */
            if (current.m_bTurretScene)
            {
                AlignRealTurret(scene, host, root);
                if (m_bAlignKeptThisFrame)
                    m_iTurretStillFrames++;
                else
                    m_iTurretStillFrames = 0;
            }

            vector sceneInHost[4], onScene[4];
            if (current.m_bTurretScene && m_iTurretStillFrames >= TURRET_STILL_FRAMES)
            {
                if (EntityUtils.GetChildToAncestorTransform(scene, host, sceneInHost))
                {
                    Math3D.MatrixInvMultiply4(sceneInHost, root, onScene);
                    AttachBodyToHost(scene, false);
                    m_Parts.m_aRigs[0].m_Part.SetLocalTransform(onScene);
                    onRealTurret = true;
                }
            }

            if (!onRealTurret)
            {
                AttachBodyToHost(host);
                m_Parts.m_aRigs[0].m_Part.SetLocalTransform(root);
            }
        }
        else
        {
            DetachBodyFromHost();

            // sub-millimetre motion is kept out of large world coordinates
            vector framePosition = a.m_aPositions[PS_FirstPersonWire.FRAME_ROOT];
            if (vector.Distance(framePosition, m_PresentationOrigin) > PRESENTATION_REBASE_DISTANCE)
                m_PresentationOrigin = framePosition;
            PS_FirstPersonWire.Blend(a, b, PS_FirstPersonWire.FRAME_ROOT, t, root);
            root[3] = vector.Lerp(a.m_aPositions[PS_FirstPersonWire.FRAME_ROOT] - m_PresentationOrigin, b.m_aPositions[PS_FirstPersonWire.FRAME_ROOT] - m_PresentationOrigin, t);
            SetWorldFromPresentation(m_Parts.m_aRigs[0].m_Part, root);
        }

        for (int n = 1, nodeCount = m_Parts.m_aRigs.Count(); n < nodeCount; n++)
        {
            if (m_Parts.m_aRigs[n].m_bRemoved)
                continue;

            float nodeT = t;
            if (isCrossing && m_Stream.m_aTouchedNodes.Contains(n))
                nodeT = 1;

            vector local[4];
            PS_FirstPersonWire.Blend(a, b, m_Stream.m_Schema.GetNodeMatrixIndex(n), nodeT, local);
            m_Parts.m_aRigs[n].m_Part.SetLocalTransform(local);
        }

        m_Parts.m_iBlendStamp++;
        foreach (int r, PS_FirstPersonBodyRig rig : m_Parts.m_aRigs)
        {
            if (rig.m_bRemoved)
                continue;

            if (shape.IsVisible(r))
                rig.m_Part.SetFlags(EntityFlags.VISIBLE);
            else
                rig.m_Part.ClearFlags(EntityFlags.VISIBLE);

            float rigT = t;
            if (isCrossing && m_Stream.m_aTouchedNodes.Contains(r))
                rigT = 1;

            int poseStart = System.GetTickCount();
            m_Parts.PoseBones(rig, a, b, rigT, rigT == t);
            int poseSpent = System.GetTickCount() - poseStart;
            if (rig.m_bModelSpace)
            {
                m_iStatModelBonesMs += poseSpent;
                m_iStatModelBones += rig.m_aBones.Count();
            }
            else
            {
                m_iStatBonesMs += poseSpent;
                m_iStatBones += rig.m_aBones.Count();
            }
        }

        // parents first, see PS_FirstPersonBodyParts::UpdateOrder
        int updateStart = System.GetTickCount();
        m_Parts.UpdateParts();
        m_iStatUpdateMs += System.GetTickCount() - updateStart;

        // not a turret this frame, or the turret not there to align
        if (!m_bAlignedThisFrame)
            ReleaseAlignedBone();

        m_bAlignedThisFrame = false;

        int sight = current.m_iAnchor;
        vector eye[4];
        PS_FirstPersonWire.Blend(a, b, PS_FirstPersonWire.FRAME_EYE, t, eye);

        if (host)
        {
            if (!PresentHostedCamera(sight, eye, camera))
                return Fail("sight not under anchor");
        }
        else if (!PresentCamera(a, b, t, sight, root, eye, camera))
        {
            return Fail("sight not under root");
        }

        fov = Math.Lerp(a.m_fFov, b.m_fFov, t);
        m_fPresentedNearPlane = Math.Lerp(a.m_fNearPlane, b.m_fNearPlane, t);
        m_iPresentedFlags = current.m_iFlags;

        PS_FirstPersonOptic.Blend(a, b, t, m_iPresentedOptic, m_iPresentedSightNode, m_aPresentedOptic);

        m_Hider.RestoreDetachedSourceParts(target, scene);
        m_Hider.RestoreCrewProxies(scene);
        m_Hider.HideSource(scene, target);
        m_Parts.UpdateBodyMeshes(target);
        m_bIsShown = true;
        if (!m_sFailure.IsEmpty())
            PS_FirstPersonLog.Write(PS_FirstPersonLog.Watcher(), string.Format("presenting again epoch %1", m_Stream.m_iEpoch));

        m_sFailure = string.Empty;
        return true;
    }

    /*
        On foot. The sight goes exactly where the sender had it and the whole body is moved rigidly under
        it, so bone rounding never moves the aim: one correction of the hierarchy, not a filter on the
        camera. Then the body is hung under the weapon carrying both cameras.
    */
    protected bool PresentCamera(PS_FirstPersonFrame a, PS_FirstPersonFrame b, float t, int sight, vector root[4], vector eye[4], out vector camera[4])
    {
        // in the presentation origin's space until the camera goes out, see m_PresentationOrigin
        vector sightInPresentation[4];
        if (sight == 0)
        {
            Math3D.MatrixCopy(root, sightInPresentation);
        }
        else
        {
            vector streamedSight[4], bodySight[4], bodySightInverse[4], correctedRoot[4];
            PS_FirstPersonWire.Blend(a, b, PS_FirstPersonWire.FRAME_ANCHOR, t, streamedSight);
            Math3D.MatrixMultiply4(root, streamedSight, sightInPresentation);

            if (!EntityUtils.GetChildToAncestorTransform(m_Parts.m_aRigs[sight].m_Part, m_Parts.m_aRigs[0].m_Part, bodySight))
                return false;

            Math3D.MatrixGetInverse4(bodySight, bodySightInverse);
            Math3D.MatrixMultiply4(sightInPresentation, bodySightInverse, correctedRoot);

            /*
                The correction is for rounding, under a millimetre. Anything bigger means the body's sight
                and the streamed one differ this frame (right after an equipment change), so the body stays
                where the stream put it.
            */
            if (IsSmallCorrection(root, correctedRoot))
            {
                Math3D.MatrixCopy(correctedRoot, root);
                SetWorldFromPresentation(m_Parts.m_aRigs[0].m_Part, root);
                m_Parts.UpdateParts();
            }
            else
            {
                Math3D.MatrixMultiply4(root, bodySight, sightInPresentation);
                if (m_iSkippedCorrectionEpoch != m_Stream.m_iEpoch)
                {
                    m_iSkippedCorrectionEpoch = m_Stream.m_iEpoch;
                    PS_FirstPersonLog.Write(PS_FirstPersonLog.Watcher(), string.Format("skipped a sight correction of %1 m, epoch %2 sight node %3 (once per schema)", vector.Distance(root[3], correctedRoot[3]), m_Stream.m_iEpoch, sight), LogLevel.WARNING);
                }
            }
        }

        /*
            The eye against the weapon carrying the sight (the top piece of equipment above it), with the
            sight's place on that weapon taken from the body itself. Both cameras hang there.
        */
        int anchor = GetEyeAnchor(sight);
        vector sightInAnchor[4];
        if (!GetSightInAnchor(sight, anchor, sightInAnchor))
            return false;

        Math3D.MatrixMultiply4(sightInPresentation, eye, camera);
        camera[3] = camera[3] + m_PresentationOrigin;

        SetPresentedCamera(sight, anchor, sightInAnchor, eye, m_Parts.m_aRigs[anchor].m_Part);
        PresentBodyUnderAnchor(anchor, root);
        return true;
    }

    /*
        In a vehicle the body already rides on the real vehicle, in one hierarchy with it, so it needs no
        correction and the body is never hung under the weapon. The camera hangs on the part it looks along:
        the body, the weapon in hand, or the turret carrying the station's sights.
    */
    protected bool PresentHostedCamera(int sight, vector eye[4], out vector camera[4])
    {
        int anchor = GetEyeAnchor(sight);
        vector sightInAnchor[4], parentWorld[4];
        if (!GetSightInAnchor(sight, anchor, sightInAnchor))
            return false;

        SetPresentedCamera(sight, anchor, sightInAnchor, eye, m_Parts.m_aRigs[anchor].m_Part);
        m_Parts.m_aRigs[anchor].m_Part.GetWorldTransform(parentWorld);
        Math3D.MatrixMultiply4(parentWorld, m_aPresentedEye, camera);
        return true;
    }

    protected bool GetSightInAnchor(int sight, int anchor, out vector sightInAnchor[4])
    {
        if (anchor == sight)
        {
            Math3D.MatrixIdentity4(sightInAnchor);
            return true;
        }

        return EntityUtils.GetChildToAncestorTransform(m_Parts.m_aRigs[sight].m_Part, m_Parts.m_aRigs[anchor].m_Part, sightInAnchor);
    }

    protected void SetPresentedCamera(int sight, int anchor, vector sightInAnchor[4], vector eye[4], IEntity parent)
    {
        vector cameraLocal[4];
        Math3D.MatrixMultiply4(sightInAnchor, eye, cameraLocal);

        m_iPresentedEyeSight = sight;
        Math3D.MatrixCopy(sightInAnchor, m_aPresentedSightInAnchor);
        m_iPresentedAnchor = anchor;
        m_PresentedCameraParent = parent;
        Math3D.MatrixCopy(cameraLocal, m_aPresentedEye);
    }

    /*
        Hung on the real entity the scene sits on, on no bone: the root was streamed against the entity
        itself, see PS_FirstPersonRecorder::Capture. Only local matrices from there on. Culled with the vehicle
        like the real character (proxy) - but not on the hidden real turret, which would take it along.
    */
    protected void AttachBodyToHost(IEntity host, bool proxy = true)
    {
        PS_FirstPersonBodyPart body = m_Parts.m_aRigs[0].m_Part;
        if (body.GetParent() != host || body.GetPivot() != -1)
        {
            DetachBodyFromHost();
            host.AddChild(body, -1, EAddChildFlags.AUTO_TRANSFORM);
            m_BodyHost = host;
        }

        if (proxy)
            body.SetFlags(EntityFlags.PROXY);
        else
            body.ClearFlags(EntityFlags.PROXY);
    }

    protected void DetachBodyFromHost()
    {
        if (m_Parts.m_aRigs.IsEmpty() || !m_Parts.m_aRigs[0].m_Part)
        {
            m_BodyHost = null;
            return;
        }

        PS_FirstPersonBodyPart body = m_Parts.m_aRigs[0].m_Part;
        IEntity parent = body.GetParent();
        if (parent && parent == m_BodyHost)
        {
            parent.RemoveChild(body, true);
            body.ClearFlags(EntityFlags.PROXY);
        }

        m_BodyHost = null;
    }

    /*
        The real turret is hidden but still lights the inside of the vehicle (hatch light portals, probe,
        shadow) and carries the crew, and it turns late, by replication. So the hull bone it hangs on is
        offset every frame to put it where the body's turret is. The offset is measured against the bone's
        own animation (last frame's offset divided out) and stays on between frames: cleared in between, the
        lag showed every frame.
    */
    protected void AlignRealTurret(IEntity scene, IEntity host, vector root[4])
    {
        m_bAlignKeptThisFrame = false;
        int bone = scene.GetPivot();
        Animation animation = host.GetAnimation();
        if (bone < 0 || !animation)
            return;

        if (host != m_AlignedHost || bone != m_iAlignedBone)
            ReleaseAlignedBone();

        vector current[4], sceneInHost[4], boneModel[4];
        if (!animation.GetBoneMatrix(bone, current) || !EntityUtils.GetChildToAncestorTransform(scene, host, sceneInHost))
            return;

        if (m_AlignedHost)
        {
            m_bAlignedThisFrame = true;

            // left alone while the real turret is where the body's is: after the body's stops, the real one
            // still turns on for a while (replicated late), and the bone alone did not show that
            if (IsSameMatrix(sceneInHost, root))
            {
                m_bAlignKeptThisFrame = true;
                return;
            }

            // the bone as its animation has it, and the scene on it: last frame's offset divided out
            vector previousInverse[4], currentInverse[4], sceneOnBone[4];
            Math3D.MatrixGetInverse4(m_aAlignedOffset, previousInverse);
            Math3D.MatrixMultiply4(current, previousInverse, boneModel);
            Math3D.MatrixGetInverse4(current, currentInverse);
            Math3D.MatrixMultiply4(currentInverse, sceneInHost, sceneOnBone);
            Math3D.MatrixMultiply4(boneModel, sceneOnBone, sceneInHost);
        }
        else
        {
            Math3D.MatrixCopy(current, boneModel);
        }

        // offset = bone^-1 * root * scene^-1 * bone: the scene moved by root * scene^-1, seen from the bone
        vector boneInverse[4], sceneInverse[4], step[4], step2[4];
        Math3D.MatrixGetInverse4(boneModel, boneInverse);
        Math3D.MatrixGetInverse4(sceneInHost, sceneInverse);
        Math3D.MatrixMultiply4(boneInverse, root, step);
        Math3D.MatrixMultiply4(step, sceneInverse, step2);
        Math3D.MatrixMultiply4(step2, boneModel, m_aAlignedOffset);
        animation.SetBoneMatrix(host, bone, m_aAlignedOffset);
        host.Update();

        m_AlignedHost = host;
        m_iAlignedBone = bone;
        m_bAlignedThisFrame = true;
    }

    // equal but for float noise: 1e-5 of a unit axis, 0.01 mm
    protected static bool IsSameMatrix(vector a[4], vector b[4])
    {
        for (int k = 0; k < 4; k++)
        {
            vector d = a[k] - b[k];
            if (Math.AbsFloat(d[0]) > 0.00001 || Math.AbsFloat(d[1]) > 0.00001 || Math.AbsFloat(d[2]) > 0.00001)
                return false;
        }

        return true;
    }

    // the hull's bone back to its own animation
    protected void ReleaseAlignedBone()
    {
        if (m_AlignedHost && !m_AlignedHost.IsDeleted() && m_AlignedHost.GetAnimation())
        {
            vector identity[4];
            Math3D.MatrixIdentity4(identity);
            m_AlignedHost.GetAnimation().SetBoneMatrix(m_AlignedHost, m_iAlignedBone, identity);
            m_AlignedHost.Update();
        }

        m_AlignedHost = null;
        m_iAlignedBone = -1;
    }

    // sights: the real ones, found by the streamed sight index; the body's copy comes from the frame
    void PresentCollimator(BaseSightsComponent sights)
    {
        SCR_CollimatorControllerComponent destination;
        SCR_CollimatorControllerComponent source;
        array<float> uv = GetPresentedOptic(PS_FirstPersonOptic.COLLIMATOR);
        SCR_CollimatorSightsComponent collimator = SCR_CollimatorSightsComponent.Cast(sights);
        if (uv && collimator && m_iPresentedSightNode >= 0 && m_iPresentedSightNode < m_Parts.m_aRigs.Count())
        {
            source = collimator.m_managerComponent;
            if (source)
                destination = m_Parts.m_aRigs[m_iPresentedSightNode].m_Collimator;
        }
        if (m_ActiveCollimator != destination)
        {
            if (m_ActiveCollimator)
                m_ActiveCollimator.PS_HideBodyReticle();
            if (m_ActiveCollimatorMaterial)
                m_ActiveCollimatorMaterial.SetUserAlphaTestParam(0);
            m_ActiveCollimatorMaterial = null;
            if (destination)
                m_ActiveCollimatorMaterial = ParametricMaterialInstanceComponent.Cast(m_Parts.m_aRigs[m_iPresentedSightNode].m_Part.FindComponent(ParametricMaterialInstanceComponent));
        }
        if (destination && m_ActiveCollimator != destination && !m_ActiveCollimatorMaterial)
            PS_FirstPersonLog.Write(PS_FirstPersonLog.Watcher(), "active copy has no parametric material component", LogLevel.WARNING);
        m_ActiveCollimator = destination;
        if (!destination)
            return;

        // ADS can hide part of the housing, the reticle aside
        if (m_ActiveCollimatorMaterial)
        {
            int alphaTest = Math.ClampInt(PS_FirstPersonWire.RoundToInt(uv[4]), 0, 255);
            m_ActiveCollimatorMaterial.SetUserAlphaTestParam(alphaTest);
        }

        destination.UpdateUVCoordinates(uv[0], uv[1], uv[2], uv[3]);
        destination.SetReticleBrightness(uv[5]);
        destination.SetReticleColors(source.m_vColor, source.m_vEmissive);
        destination.SetReticleIndex(source.m_ReticleMap);
        destination.SetReticleBrightnessScale(uv[6]);
    }

    protected float GetPlaybackDelay()
    {
        return Math.Clamp(m_Stream.m_fFramePeriod + m_Stream.m_fLateness + PLAYBACK_DELAY_MARGIN_MS, PLAYBACK_MIN_DELAY_MS, PLAYBACK_MAX_DELAY_MS);
    }

    protected void CountPlayback(float timeSlice, bool stalled)
    {
        m_iStatPresents++;
        float delay = GetPlaybackDelay();
        m_fStatDelaySum += delay;
        if (delay > m_fStatDelayMax)
            m_fStatDelayMax = delay;

        m_fStatLatenessSum += m_Stream.m_fLateness;

        if (stalled)
        {
            m_fStatDryMs += timeSlice * 1000;
            m_fStatDryRunMs += timeSlice * 1000;
            if (m_fStatDryRunMs > m_fStatDryMaxMs)
                m_fStatDryMaxMs = m_fStatDryRunMs;
        }
        else
        {
            m_fStatDryRunMs = 0;
        }
    }

    // this window's rows, for the log and the debug panel; then counting starts over
    void AddStatsRows(notnull PS_FirstPersonDebugRows rows, float seconds)
    {
        if (m_iStatPresents == 0)
        {
            rows.Add("Body", string.Format("not shown; frames in %1/s, %2 ms/s", Math.Round(m_Stream.m_iStatFrames / seconds), (m_Stream.m_iStatReceiveMs / seconds).ToString(1, 1)));
            ResetStats();
            return;
        }

        float presents = m_iStatPresents;
        rows.Add("Frames", string.Format("%1/s in, %2/s shown, stalls %3, dry %4 ms (longest %5)",
            Math.Round(m_Stream.m_iStatFrames / seconds), Math.Round(presents / seconds), m_iStatStalls, Math.Round(m_fStatDryMs), Math.Round(m_fStatDryMaxMs)));
        rows.Add("Delay", string.Format("avg %1 ms (max %2), lateness avg %3, longest arrival gap %4",
            Math.Round(m_fStatDelaySum / presents), Math.Round(m_fStatDelayMax), Math.Round(m_fStatLatenessSum / presents), m_Stream.m_iStatArrivalGapMax));
        rows.Add("Schemas", string.Format("%1 switches, old pose held up to %2 ms", m_Stream.m_iStatSwitches, m_Stream.m_iStatSwitchWaitMax));
        rows.Add("Present", string.Format("%1 ms a frame (longest %2): bones %3, model %4, parts %5",
            (m_iStatPresentMs / presents).ToString(1, 2), m_iStatPresentMax, (m_iStatBonesMs / presents).ToString(1, 2), (m_iStatModelBonesMs / presents).ToString(1, 2), (m_iStatUpdateMs / presents).ToString(1, 2)));
        rows.Add("Load", string.Format("%1 local + %2 model-space bones a frame, %3 rigs; frames in %4 ms/s, longest call %5",
            Math.Round(m_iStatBones / presents), Math.Round(m_iStatModelBones / presents), m_Parts.m_aRigs.Count(), (m_Stream.m_iStatReceiveMs / seconds).ToString(1, 1), m_Stream.m_iStatReceiveMax));
        rows.Add("Rebuilds", string.Format("%1, %2 ms (longest %3); longest game frame %4 ms", m_iStatRebuilds, m_iStatRebuildMs, m_iStatRebuildMax, m_iStatFrameGapMax));
        ResetStats();
    }

    protected void ResetStats()
    {
        m_iStatBonesMs = 0;
        m_iStatModelBonesMs = 0;
        m_iStatUpdateMs = 0;
        m_iStatBones = 0;
        m_iStatModelBones = 0;

        m_Stream.m_iStatFrames = 0;
        m_iStatPresents = 0;
        m_iStatStalls = 0;
        m_fStatDryMs = 0;
        m_fStatDryMaxMs = 0;
        m_fStatDelaySum = 0;
        m_fStatDelayMax = 0;
        m_fStatLatenessSum = 0;
        m_Stream.m_iStatSwitches = 0;
        m_Stream.m_iStatSwitchWaitMax = 0;
        m_Stream.m_iStatArrivalGapMax = 0;
        m_iStatPresentMs = 0;
        m_iStatPresentMax = 0;
        m_Stream.m_iStatReceiveMs = 0;
        m_Stream.m_iStatReceiveMax = 0;
        m_iStatRebuildMs = 0;
        m_iStatRebuildMax = 0;
        m_iStatRebuilds = 0;
        m_iStatFrameGapMax = 0;
    }

    /*
        The target time follows the clock offset, which steps every time a frame arrives faster or slower
        than the last. Played straight, those steps are jumps of a few milliseconds back and forth, which a
        turning head shows as shake. So playback runs at real time and is only nudged towards the target.
    */
    protected float AdvancePlayTime(int now, float timeSlice)
    {
        float goal = now - m_Stream.m_fClockOffset - GetPlaybackDelay();
        if (!m_Stream.m_bIsPlaying || Math.AbsFloat(goal - m_fPlayTime) > PLAYBACK_SNAP_MS)
        {
            m_fPlayTime = goal;
            m_Stream.m_bIsPlaying = true;
            return m_fPlayTime;
        }

        float correction = Math.Clamp((goal - m_fPlayTime) * PLAYBACK_GAIN, -PLAYBACK_MAX_CORRECTION, PLAYBACK_MAX_CORRECTION);
        m_fPlayTime += timeSlice * 1000 * (1 + correction);
        return m_fPlayTime;
    }

    // from the sight up to the piece of equipment hanging straight off the character
    protected int GetEyeAnchor(int sight)
    {
        int anchor = sight;
        while (anchor > 0 && m_Stream.m_Schema.m_aNodes[anchor].m_iParent > 0)
        {
            anchor = m_Stream.m_Schema.m_aNodes[anchor].m_iParent;
        }

        return anchor;
    }

    // what the sender's camera clipped at, 0 when the body is not up
    float GetPresentedNearPlane()
    {
        if (!m_bIsShown)
            return 0;

        return m_fPresentedNearPlane;
    }

    protected void SetWorldFromPresentation(PS_FirstPersonBodyPart part, vector inPresentation[4])
    {
        vector world[4];
        Math3D.MatrixCopy(inPresentation, world);
        world[3] = world[3] + m_PresentationOrigin;
        part.SetWorldTransform(world);
    }

    // animated in the recorded hierarchy, drawn under the weapon carrying both cameras
    protected void RestorePoseHierarchy()
    {
        if (m_iRenderAnchor <= 0 || m_iRenderAnchor >= m_Parts.m_aRigs.Count())
        {
            m_iRenderAnchor = -1;
            return;
        }
        // parts can be gone already when the world is torn down under the body
        PS_FirstPersonBodyPart body = m_Parts.m_aRigs[0].m_Part;
        PS_FirstPersonBodyPart weapon = m_Parts.m_aRigs[m_iRenderAnchor].m_Part;
        if (weapon && !weapon.IsDeleted())
        {
            if (body && !body.IsDeleted())
            {
                weapon.RemoveChild(body, false);
                body.ClearFlags(EntityFlags.PROXY);
                SetWorldFromPresentation(body, m_aPoseBodyInPresentation);
            }

            if (m_RenderAnchorParent && !m_RenderAnchorParent.IsDeleted())
            {
                weapon.SetLocalTransform(m_aPoseAnchorLocal);
                m_RenderAnchorParent.AddChild(weapon, m_iRenderAnchorPivot, EAddChildFlags.AUTO_TRANSFORM);
                weapon.SetFlags(EntityFlags.PROXY);
            }
        }

        m_RenderAnchorParent = null;
        m_iRenderAnchor = -1;
    }

    protected void PresentBodyUnderAnchor(int anchor, vector bodyInPresentation[4])
    {
        if (anchor <= 0 || anchor >= m_Parts.m_aRigs.Count())
            return;
        PS_FirstPersonBodyPart body = m_Parts.m_aRigs[0].m_Part;
        PS_FirstPersonBodyPart weapon = m_Parts.m_aRigs[anchor].m_Part;
        vector weaponInBody[4], bodyInWeapon[4], weaponInPresentation[4];
        if (!EntityUtils.GetChildToAncestorTransform(weapon, body, weaponInBody) || PS_FirstPersonBodyParts.IsSingular(weaponInBody))
            return;
        Math3D.MatrixCopy(bodyInPresentation, m_aPoseBodyInPresentation);
        weapon.GetLocalTransform(m_aPoseAnchorLocal);
        Math3D.MatrixMultiply4(bodyInPresentation, weaponInBody, weaponInPresentation);
        Math3D.MatrixGetInverse4(weaponInBody, bodyInWeapon);

        m_RenderAnchorParent = weapon.GetParent();
        m_iRenderAnchorPivot = weapon.GetPivot();
        m_RenderAnchorParent.RemoveChild(weapon, false);
        SetWorldFromPresentation(weapon, weaponInPresentation);
        weapon.ClearFlags(EntityFlags.PROXY);
        body.SetLocalTransform(bodyInWeapon);
        weapon.AddChild(body, -1, EAddChildFlags.AUTO_TRANSFORM);

        /*
            Culled with the weapon: by its own rest pose bounds the body dropped out of view crouched on the
            move, the arm and sleeve with it.
        */
        body.SetFlags(EntityFlags.PROXY);
        weapon.Update();
        m_Parts.UpdateParts();
        m_iRenderAnchor = anchor;
    }

    //------------------------------------------------------------------------------------------------
    // What the sight showed on the sender, for the frame just presented
    //------------------------------------------------------------------------------------------------
    // null unless the body is up and the last frame carried an optic of this kind
    array<float> GetPresentedOptic(int kind)
    {
        if (!m_bIsShown || m_iPresentedOptic != kind || m_aPresentedOptic.Count() != PS_FirstPersonOptic.GetValueCount(kind))
            return null;

        return m_aPresentedOptic;
    }

    // the equipment anchor, or the scene's root without one
    IEntity GetPresentedCameraParent(out vector eye[4])
    {
        if (!m_bIsShown || !m_PresentedCameraParent)
            return null;

        Math3D.MatrixCopy(m_aPresentedEye, eye);
        return m_PresentedCameraParent;
    }

    /*
        The PiP camera hangs on the weapon body, as vanilla hangs the player's own, at the sight's place on
        the weapon (from the body) times the sender's camera against the sight. On the sight part, which
        sits on a bone, the front sight shook a pixel in the scope.
    */
    IEntity GetPresentedOpticParent(vector cameraInSight[4], out vector local[4])
    {
        if (m_iPresentedSightNode == m_iPresentedEyeSight && m_iPresentedAnchor > 0 && m_iPresentedAnchor < m_Parts.m_aRigs.Count())
        {
            Math3D.MatrixMultiply4(m_aPresentedSightInAnchor, cameraInSight, local);
            return m_Parts.m_aRigs[m_iPresentedAnchor].m_Part;
        }

        Math3D.MatrixCopy(cameraInSight, local);
        return GetPresentedSightPart();
    }

    IEntity GetPresentedSightPart()
    {
        if (!m_bIsShown || m_iPresentedSightNode < 0 || m_iPresentedSightNode >= m_Parts.m_aRigs.Count())
            return null;

        return m_Parts.m_aRigs[m_iPresentedSightNode].m_Part;
    }

    /*
        A PiP sight renders the world from just in front of its objective, and the scope's own mesh must
        not be in that picture. Only the body needs this - the real character is out of every camera.
    */
    void SetPipCamera(int pipCameraIndex)
    {
        IEntity part;
        if (pipCameraIndex >= 0 && pipCameraIndex < 32)
            part = GetPresentedSightPart();
        else
            pipCameraIndex = -1;

        // called every frame; only a change touches the masks
        if (part == m_PipMaskedPart && pipCameraIndex == m_iPipMaskedIndex)
            return;

        RestorePipMask();
        if (!part)
            return;

        int previous = part.SetCameraMask(0);
        part.SetCameraMask(previous & ~(1 << pipCameraIndex));

        m_PipMaskedPart = part;
        m_iPipMaskedIndex = pipCameraIndex;
        m_iPipMaskedPrevious = previous;
    }

    protected void RestorePipMask()
    {
        if (m_PipMaskedPart)
            m_PipMaskedPart.SetCameraMask(m_iPipMaskedPrevious);

        m_PipMaskedPart = null;
        m_iPipMaskedIndex = -1;
    }

    // back to the real character, keeping what was received
    void Pause()
    {
        PresentCollimator(null);
        m_Hider.RestoreSource();
        ReleaseAlignedBone();
        m_Stream.m_bIsPlaying = false;
        m_PresentedCameraParent = null;
        m_iLastPresentCall = 0;     // a pause is not a game frame

        // not left on a vehicle that may go away with it
        RestorePoseHierarchy();
        DetachBodyFromHost();

        if (!m_bIsShown)
            return;

        foreach (PS_FirstPersonBodyRig rig : m_Parts.m_aRigs)
        {
            if (rig.m_Part)
                rig.m_Part.ClearFlags(EntityFlags.VISIBLE);
        }

        m_bIsShown = false;
    }

    protected void ReleaseBody()
    {
        PresentCollimator(null);
        RestorePoseHierarchy();
        DetachBodyFromHost();
        RestorePipMask();
        m_PresentedCameraParent = null;
        m_Parts.Release();
        m_bIsShown = false;
    }

    void Release()
    {
        Pause();
        ReleaseBody();

        m_Stream = new PS_FirstPersonStream();
        ResetStats();
    }

    void ~PS_FirstPersonBody()
    {
        Release();
    }
}
