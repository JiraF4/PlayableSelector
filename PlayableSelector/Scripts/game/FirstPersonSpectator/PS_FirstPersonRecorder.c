// Captures one complete pose and encodes independent frames against a fixed baseline.
//------------------------------------------------------------------------------------------------
class PS_FirstPersonRecorder
{
    protected static const int TOPOLOGY_CHECK_MS = 250;
    // a character over the limits fails the same way every time; Build is not cheap
    protected static const int BUILD_RETRY_MS = 1000;

    /*
        A delta keeps the index and the matrices of everything it drops (PS_FirstPersonSchema::ApplyDelta), and a
        watcher joining later gets the full schema and every delta since. Past these the next change goes
        out as a full schema again.
    */
    protected static const int MAX_DELTAS = 96;
    protected static const int MAX_REMOVED_NODES = 48;

    protected ChimeraCharacter m_Character;
    protected IEntity m_Scene;                                  // the character, or the turret branch around it
    protected IEntity m_ReloadHandItem;
    protected ref PS_FirstPersonSchema m_Schema;
    protected ref array<ref PS_FirstPersonSchemaPart> m_aSchemaParts = {};   // the last schema or delta as it goes out
    protected ref array<IEntity> m_aSources = {};               // one per node, null for a dropped one
    protected ref array<int> m_aSourcePivots = {};              // each source's pivot on its parent when built
    protected ref array<IEntity> m_aSkeletonSources = {};       // one per skeleton
    protected ref array<ref array<int>> m_aSkeletonBones = {};  // bone ids on the source, in schema order
    protected ref array<bool> m_aSkeletonRemoved = {};          // its node was dropped by a delta
    protected int m_iEpoch;
    protected int m_iNextTopologyCheck;
    protected ref array<int> m_aMatrices = {};  // this capture's, slot by slot, see CaptureMatrices
    protected ref array<int> m_aMasks = {};     // per slot, which of its words differ from the baseline

    // diagnostics, ms of GetTickCount summed over captures; read and cleared by TakeStats
    protected int m_iStatChangeMs;          // attachment and topology checks, Update, Build
    protected int m_iStatMatricesMs;        // reading and packing every matrix
    protected int m_iStatMatrices;
    protected int m_iStatChanged;           // matrices that differ from the baseline
    protected int m_iStatDiffMs;            // header, visibility, difference from the baseline

    string TakeStats(int captures)
    {
        if (captures < 1)
            captures = 1;

        string stats = string.Format("checks and rebuilds %1 ms, matrices %2 ms (%3 a frame, %4 changed), diff %5 ms", m_iStatChangeMs, m_iStatMatricesMs, m_iStatMatrices / captures, m_iStatChanged / captures, m_iStatDiffMs);
        m_iStatChangeMs = 0;
        m_iStatMatricesMs = 0;
        m_iStatMatrices = 0;
        m_iStatChanged = 0;
        m_iStatDiffMs = 0;
        return stats;
    }

    protected int m_iNextBuild;

    int GetEpoch()
    {
        return m_iEpoch;
    }

    PS_FirstPersonSchema GetSchema()
    {
        return m_Schema;
    }

    array<ref PS_FirstPersonSchemaPart> GetSchemaParts()
    {
        return m_aSchemaParts;
    }

    // the next capture builds and announces a fresh schema, under a new epoch
    void Invalidate()
    {
        m_Schema = null;
        m_Character = null;
        m_Scene = null;
        m_iNextBuild = 0;
    }

    /*
        sightEntity: the owner of the current sights (see PS_FirstPersonSpectatorComponent::GetBodyAnchor),
        or null. The eye and the sight's place in the character are streamed against it; the watcher hangs
        its camera on the weapon carrying it and lines the body up on it.

        isNewSchema comes back true when the receivers need GetSchemaParts - a full schema or a delta - before
        this frame makes sense to them.
    */
    bool Capture(ChimeraCharacter character, CameraBase camera, IEntity sightEntity, PS_FirstPersonOptic optic, int stateFlags, out bool isNewSchema, notnull array<int> packet)
    {
        isNewSchema = false;
        if (!character || !camera)
            return false;

        IEntity scene = PS_FirstPersonSchema.GetScene(character);

        /*
            The root is the scene (PS_FirstPersonSchema::GetScene). When it sits on something - a seat's vehicle,
            the hull carrying the turret - it is streamed against that entity, which the watcher has too, so
            the body rides on it there as the player does here.

            Against the entity through the bone, not against the bone: the hull's animation turns the turret
            bone from the gunner's input, and read against the bone the watcher got that turn late.
        */
        IEntity host = scene.GetParent();
        bool hosted = host != null;
        vector root[4], sightInRoot[4], eye[4];
        if (hosted)
        {
            // before any schema is made: one made and not sent would leave the watchers behind for good
            if (!EntityUtils.GetChildToAncestorTransform(scene, host, root))
                return false;
        }
        else
        {
            scene.GetWorldTransform(root);
        }

        int now = System.GetTickCount();
        int statStart = now;
        IEntity reloadHandItem = GetReloadHandItem(character);
        if (m_Schema && (character != m_Character || scene != m_Scene))
            m_Schema = null;

        // what is worn or held changed: what stays keeps its node, see Update
        bool isChanged = false;
        if (m_Schema && (reloadHandItem != m_ReloadHandItem || !AreSourcesValid() || HasAttachmentMoved()))
            isChanged = true;

        if (m_Schema && !isChanged && now >= m_iNextTopologyCheck)
        {
            m_iNextTopologyCheck = now + TOPOLOGY_CHECK_MS;
            isChanged = HasTopologyChanged(character, reloadHandItem);
        }

        if (isChanged && !Update(character, reloadHandItem, isNewSchema))
            m_Schema = null;

        bool isFull = !m_Schema;
        if (isFull)
        {
            if (now < m_iNextBuild)
                return false;

            if (!Build(character, reloadHandItem))
            {
                m_Schema = null;
                m_iNextBuild = now + BUILD_RETRY_MS;
                return false;
            }

            // its baseline is this very frame, below
            m_Schema.m_aBaseline.Resize(m_Schema.GetStreamedMatrixCount() * PS_FirstPersonWire.MATRIX_WORDS);

            RememberPivots();
        }

        int statMatrices = System.GetTickCount();
        m_iStatChangeMs += statMatrices - statStart;

        /*
            The eye against the sight, down their shared hierarchy: two world matrices subtracted are each
            rounded at map scale, a different error every frame. Without sights, against the scene.
        */
        int sight = 0;
        if (sightEntity)
            sight = m_aSources.Find(sightEntity);

        IEntity eyeOwner = scene;
        if (sight > 0 && EntityUtils.GetChildToAncestorTransform(sightEntity, scene, sightInRoot))
        {
            eyeOwner = sightEntity;
        }
        else
        {
            sight = 0;
            Math3D.MatrixIdentity4(sightInRoot);
        }

        GetEyeAgainst(eyeOwner, camera, eye);

        array<int> matrices = m_aMatrices;
        CaptureMatrices(matrices);
        int statDiff = System.GetTickCount();
        m_iStatMatricesMs += statDiff - statMatrices;
        m_iStatMatrices += matrices.Count() / PS_FirstPersonWire.MATRIX_WORDS;

        // the epoch only moves on for a schema that goes out
        if (isFull)
        {
            m_Schema.m_aBaseline.Copy(matrices);
            m_aMasks.Clear();
            m_aMasks.Resize(matrices.Count() / PS_FirstPersonWire.MATRIX_WORDS);
            if (!m_Schema.Split(m_iEpoch + 1, m_aSchemaParts))
            {
                m_Schema = null;
                m_iNextBuild = now + BUILD_RETRY_MS;
                return false;
            }

            m_iEpoch++;
            m_Schema.m_iLineage = m_iEpoch;
            isNewSchema = true;
            PS_FirstPersonLog.Write(PS_FirstPersonLog.Sender(), string.Format("body schema epoch %1 baseline %2 words, checksum %3", m_iEpoch, m_Schema.m_aBaseline.Count(), m_Schema.GetBaselineChecksum()));
        }

        /*
            Stamped with the frame's world time, which the pose belongs to: with uneven frames the tick count
            at this call lands a few ms off it, and the body jerked against the weapon.
        */
        int stamp = PS_FirstPersonWire.RoundToInt(character.GetWorld().GetWorldTime());

        PS_FirstPersonWire.PackHeader(stamp, sight, camera.GetVerticalFOV(), camera.GetNearPlane(), root, eye, sightInRoot, hosted, scene != character, stateFlags, packet);

        int sightNode = -1;
        if (optic && optic.m_Sight)
            sightNode = m_aSources.Find(optic.m_Sight);

        PS_FirstPersonWire.PackOptic(optic, sightNode, packet);

        // a dropped node is never drawn
        array<bool> visible = {};
        foreach (int node, IEntity source : m_aSources)
        {
            visible.Insert(!m_Schema.m_aNodes[node].m_bRemoved && (source.GetFlags() & EntityFlags.VISIBLE) != 0);
        }

        PS_FirstPersonWire.PackVisibility(visible, packet);
        int changed = PS_FirstPersonWire.PackChanges(matrices, m_aMasks, m_Schema, packet);
        m_iStatDiffMs += System.GetTickCount() - statDiff;
        m_iStatChanged += changed;
        return true;
    }

    /*
        Every part against its parent (and the parent's bone), exactly as attached, so a rigid attachment is
        the same number every frame. Read against the character, each part got an error of its own and shook.
        Each where the schema put it (PS_FirstPersonSchema::AssignSlots); a dropped node keeps its baseline.
    */
    protected void CaptureMatrices(notnull array<int> matrices)
    {
        array<int> baseline = m_Schema.m_aBaseline;
        matrices.Copy(baseline);
        m_aMasks.Clear();
        m_aMasks.Resize(baseline.Count() / PS_FirstPersonWire.MATRIX_WORDS);
        for (int i = 1, count = m_aSources.Count(); i < count; i++)
        {
            PS_FirstPersonNode node = m_Schema.m_aNodes[i];
            if (node.m_bRemoved)
                continue;

            vector local[4];
            m_aSources[i].GetLocalTransform(local);
            m_aMasks[node.m_iMatrix] = PS_FirstPersonWire.PackMatrixAt(local, matrices, node.m_iMatrix * PS_FirstPersonWire.MATRIX_WORDS, baseline);
        }

        foreach (int s, IEntity skeletonSource : m_aSkeletonSources)
        {
            if (m_aSkeletonRemoved[s])
                continue;

            Animation animation = skeletonSource.GetAnimation();
            bool modelSpace = m_Schema.m_aModelSpace[s];
            int first = m_Schema.m_aFirstMatrix[s];
            foreach (int b, int bone : m_aSkeletonBones[s])
            {
                vector boneTransform[4];
                ReadBone(animation, bone, modelSpace, boneTransform);
                int slot = first + b;
                m_aMasks[slot] = PS_FirstPersonWire.PackMatrixAt(boneTransform, matrices, slot * PS_FirstPersonWire.MATRIX_WORDS, baseline);
            }
        }
    }

    static void ReadBone(Animation animation, int bone, bool modelSpace, out vector boneTransform[4])
    {
        if (modelSpace)
            animation.GetBoneMatrix(bone, boneTransform);
        else
            animation.GetBoneLocalMatrix(bone, boneTransform);
    }

    protected void RememberPivots()
    {
        m_aSourcePivots.Clear();
        foreach (IEntity source : m_aSources)
        {
            if (source)
                m_aSourcePivots.Insert(source.GetPivot());
            else
                m_aSourcePivots.Insert(-1);
        }
    }

    /*
        The equipment changed: only the difference goes out, as a delta on the watchers' schema
        (PS_FirstPersonSchema::ApplyDelta):
            - what moved is the same entity: it keeps its node, and only its new parent and bone go out;
            - what is new takes a dropped node's index with the same mesh when there is one, so the watcher
              shows the part it already has;
            - what is gone is dropped.
        isSent: there is a delta to send (GetSchemaParts). Returns false when only a full schema will do.
    */
    protected bool Update(ChimeraCharacter character, IEntity reloadHandItem, out bool isSent)
    {
        isSent = false;
        if (m_Schema.m_iDeltas >= MAX_DELTAS)
            return false;

        PS_FirstPersonBodyBuilder candidate = new PS_FirstPersonBodyBuilder(false);
        if (!candidate.Build(character, reloadHandItem))
            return false;

        // the body's own skeleton, which clothing is matched against, has to be the same one
        PS_FirstPersonSchema built = candidate.m_Schema;
        if (built.m_aBoneHashes[0] != m_Schema.m_aBoneHashes[0] || built.m_aBoneCounts[0] != m_Schema.m_aBoneCounts[0])
            return false;

        array<int> matches = {};
        MatchNodes(candidate, false, matches);
        if (matches[0] != 0)
            return false;

        // the candidate's nodes that are here already, before the new ones get indices of their own
        array<int> kept = {};
        foreach (int j, int match : matches)
        {
            if (j > 0 && match >= 0)
                kept.Insert(j);
        }

        array<int> ints = {};
        array<string> strings = {};
        array<int> removed = {};
        array<int> vacant = {};             // dropped indices, before or now, that a new node can take
        for (int k = 1, nodeCount = m_aSources.Count(); k < nodeCount; k++)
        {
            if (!m_Schema.m_aNodes[k].m_bRemoved)
            {
                if (matches.Contains(k))
                    continue;

                ints.Insert(PS_FirstPersonSchema.OP_REMOVE);
                ints.Insert(k);
                removed.Insert(k);
            }

            vacant.Insert(k);
        }

        // in the candidate's order, so a parent that is new as well already has its index
        array<int> addedIndices = {};
        array<IEntity> addedSources = {};
        array<int> addedSkeletons = {};         // the candidate's, appended
        array<int> reusedSkeletons = {};        // a dropped node's, taken over with its node
        array<int> reusedSkeletonsFrom = {};    // the candidate's each now reads
        int nextNode = m_aSources.Count();
        int nextSkeleton = m_aSkeletonSources.Count();
        foreach (int a, PS_FirstPersonNode node : built.m_aNodes)
        {
            if (matches[a] >= 0)
                continue;

            bool isRevived;
            int index = TakeVacant(vacant, node, isRevived);
            int skeleton = node.m_iSkeleton;
            if (skeleton > 0)
            {
                int previous = -1;
                if (index >= 0)
                    previous = m_Schema.m_aNodes[index].m_iSkeleton;

                if (previous > 0 && IsSameSkeleton(previous, candidate, skeleton))
                {
                    reusedSkeletons.Insert(previous);
                    reusedSkeletonsFrom.Insert(skeleton);
                    skeleton = previous;
                }
                else
                {
                    candidate.WriteSkeleton(skeleton, ints);
                    addedSkeletons.Insert(skeleton);
                    skeleton = nextSkeleton;
                    nextSkeleton++;
                }
            }

            bool isAppended = index < 0;
            if (isAppended)
            {
                index = nextNode;
                nextNode++;
            }

            if (isRevived)
                ints.Insert(PS_FirstPersonSchema.OP_REVIVE);
            else
                ints.Insert(PS_FirstPersonSchema.OP_NODE);

            ints.Insert(index);
            ints.Insert(matches[node.m_iParent]);
            ints.Insert(skeleton);
            ints.Insert(node.m_iRole);
            if (isAppended)
            {
                vector local[4];
                candidate.m_aSources[a].GetLocalTransform(local);
                PS_FirstPersonWire.PackMatrix(local, ints);
            }

            // see PS_FirstPersonSchema::ApplyDelta: a revived node is the dropped one's mesh and materials
            if (isRevived)
            {
                strings.Insert(node.m_sPivot);
            }
            else
            {
                strings.Insert(node.m_Mesh);
                strings.Insert(node.m_sPivot);
                strings.Insert(node.m_sRemap);
            }

            matches[a] = index;
            addedIndices.Insert(index);
            addedSources.Insert(candidate.m_aSources[a]);
        }

        // last, as the parent can be one just added
        foreach (int m : kept)
        {
            PS_FirstPersonNode moving = built.m_aNodes[m];
            int movedIndex = matches[m];
            int parentIndex = matches[moving.m_iParent];
            PS_FirstPersonNode current = m_Schema.m_aNodes[movedIndex];
            if (parentIndex == current.m_iParent && moving.m_sPivot == current.m_sPivot)
                continue;

            ints.Insert(PS_FirstPersonSchema.OP_MOVE);
            ints.Insert(movedIndex);
            ints.Insert(parentIndex);
            strings.Insert(moving.m_sPivot);
        }

        if (ints.IsEmpty())
        {
            m_ReloadHandItem = reloadHandItem;
            RememberPivots();
            return true;
        }

        PS_FirstPersonSchema next = m_Schema.CloneSchema();
        if (!next.ApplyDelta(ints, strings) || next.m_iRemovedNodes > MAX_REMOVED_NODES)
            return false;

        if (!PS_FirstPersonSchemaPart.Cut(ints, strings, m_iEpoch + 1, m_iEpoch, m_aSchemaParts))
            return false;

        // the dropped nodes as they were, before a new one took their index
        foreach (int dropped : removed)
        {
            m_aSources[dropped] = null;
            int droppedSkeleton = m_Schema.m_aNodes[dropped].m_iSkeleton;
            if (droppedSkeleton > 0)
            {
                m_aSkeletonSources[droppedSkeleton] = null;
                m_aSkeletonRemoved[droppedSkeleton] = true;
            }
        }

        foreach (int addedSkeleton : addedSkeletons)
        {
            m_aSkeletonSources.Insert(candidate.m_aSkeletonSources[addedSkeleton]);
            m_aSkeletonBones.Insert(candidate.m_aSkeletonBones[addedSkeleton]);
            m_aSkeletonRemoved.Insert(false);
        }

        foreach (int r, int reusedSkeleton : reusedSkeletons)
        {
            m_aSkeletonSources[reusedSkeleton] = candidate.m_aSkeletonSources[reusedSkeletonsFrom[r]];
            m_aSkeletonBones[reusedSkeleton] = candidate.m_aSkeletonBones[reusedSkeletonsFrom[r]];
            m_aSkeletonRemoved[reusedSkeleton] = false;
        }

        // the appended ones come in order, after the ones taking a dropped index
        foreach (int t, int addedIndex : addedIndices)
        {
            if (addedIndex == m_aSources.Count())
                m_aSources.Insert(addedSources[t]);
            else
                m_aSources[addedIndex] = addedSources[t];
        }

        m_Schema = next;
        m_ReloadHandItem = reloadHandItem;
        m_iEpoch++;
        RememberPivots();
        isSent = true;
        return true;
    }

    /*
        A dropped node's index for a new one, so the schema does not grow with every grenade thrown and
        every magazine dropped: one with the same mesh first - the watcher has that very part there and only
        shows it again (isRevived) - else any, whose part the watcher makes anew. -1 when none is free.
    */
    protected int TakeVacant(notnull array<int> vacant, PS_FirstPersonNode node, out bool isRevived)
    {
        isRevived = false;
        foreach (int i, int index : vacant)
        {
            PS_FirstPersonNode dropped = m_Schema.m_aNodes[index];
            if (dropped.IsSameMesh(node))
            {
                vacant.Remove(i);
                isRevived = true;
                return index;
            }
        }

        if (vacant.IsEmpty())
            return -1;

        int taken = vacant[0];
        vacant.RemoveOrdered(0);
        return taken;
    }

    protected bool IsSameSkeleton(int skeleton, PS_FirstPersonBodyBuilder other, int otherSkeleton)
    {
        return m_Schema.m_aBoneCounts[skeleton] == other.m_Schema.m_aBoneCounts[otherSkeleton]
            && m_Schema.m_aBoneHashes[skeleton] == other.m_Schema.m_aBoneHashes[otherSkeleton]
            && m_Schema.m_aModelSpace[skeleton] == other.m_Schema.m_aModelSpace[otherSkeleton];
    }

    /*
        For each node of other - built from the same character just now - the node here that stands for the
        same thing, or -1: the same entity with the same mesh and role, wherever it hangs now. A probe has no
        materials or skeletons to compare; a full build must match those too.
    */
    protected void MatchNodes(PS_FirstPersonBodyBuilder other, bool isProbe, notnull array<int> matches)
    {
        matches.Clear();
        foreach (int j, PS_FirstPersonNode otherNode : other.m_Schema.m_aNodes)
        {
            int k = m_aSources.Find(other.m_aSources[j]);
            if (k >= 0 && !IsSameNode(other, j, k, isProbe))
                k = -1;

            matches.Insert(k);
        }
    }

    protected bool IsSameNode(PS_FirstPersonBodyBuilder other, int j, int k, bool isProbe)
    {
        PS_FirstPersonNode node = m_Schema.m_aNodes[k];
        PS_FirstPersonNode otherNode = other.m_Schema.m_aNodes[j];
        if (node.m_bRemoved || node.m_Mesh != otherNode.m_Mesh || node.m_iRole != otherNode.m_iRole)
            return false;

        if (j == 0 || k == 0)
            return j == k;

        if (isProbe)
            return true;

        if (node.m_sRemap != otherNode.m_sRemap)
            return false;

        int skeleton = node.m_iSkeleton;
        int otherSkeleton = otherNode.m_iSkeleton;
        if (skeleton <= 0 || otherSkeleton <= 0)
            return skeleton == otherSkeleton;

        return m_aSkeletonSources[skeleton] == other.m_aSkeletonSources[otherSkeleton] && IsSameSkeleton(skeleton, other, otherSkeleton);
    }

    /*
        The eye against its owner down the hierarchy only (vanilla's camera is a child of the character).
        Through world space it came rounded to the map's float grid, and the camera zigzagged against the
        other crew.
    */
    protected static void GetEyeAgainst(notnull IEntity owner, notnull CameraBase camera, out vector eye[4])
    {
        if (GetEyeDownHierarchy(owner, camera, eye))
            return;

        // a camera with nothing in common with the owner
        vector ownerWorld[4], cameraWorld[4];
        owner.GetWorldTransform(ownerWorld);
        camera.GetWorldCameraTransform(cameraWorld);
        Math3D.MatrixInvMultiply4(ownerWorld, cameraWorld, eye);
    }

    protected static bool GetEyeDownHierarchy(IEntity owner, CameraBase camera, out vector eye[4])
    {
        IEntity cameraParent = camera.GetParent();
        if (!cameraParent || camera.GetPivot() != -1)
            return false;

        IEntity root = owner.GetRootParent();
        if (cameraParent.GetRootParent() != root)
            return false;

        vector ownerInRoot[4], parentInRoot[4], cameraLocal[4], cameraInRoot[4];
        if (!GetInRoot(owner, root, ownerInRoot) || !GetInRoot(cameraParent, root, parentInRoot))
            return false;

        camera.GetLocalTransform(cameraLocal);
        Math3D.MatrixMultiply4(parentInRoot, cameraLocal, cameraInRoot);
        Math3D.MatrixInvMultiply4(ownerInRoot, cameraInRoot, eye);
        return true;
    }

    protected static bool GetInRoot(IEntity entity, IEntity root, out vector inRoot[4])
    {
        if (entity == root)
        {
            Math3D.MatrixIdentity4(inRoot);
            return true;
        }

        return EntityUtils.GetChildToAncestorTransform(entity, root, inRoot);
    }

    protected bool AreSourcesValid()
    {
        foreach (int i, IEntity source : m_aSources)
        {
            if (!m_Schema.m_aNodes[i].m_bRemoved && (!source || source.IsDeleted()))
                return false;
        }

        foreach (int s, IEntity skeletonSource : m_aSkeletonSources)
        {
            if (!m_aSkeletonRemoved[s] && (!skeletonSource || !skeletonSource.GetAnimation()))
                return false;
        }

        return true;
    }

    /*
        On every capture, as it is cheap: a weapon moving to the back changes parent at once, and a frame read
        against the new attachment but posed on the old one spun the body round it until the full check.
    */
    protected bool HasAttachmentMoved()
    {
        if (m_aSourcePivots.Count() != m_aSources.Count())
            return true;

        for (int i = 1, count = m_aSources.Count(); i < count; i++)
        {
            if (m_Schema.m_aNodes[i].m_bRemoved)
                continue;

            IEntity source = m_aSources[i];
            if (source.GetParent() != m_aSources[m_Schema.m_aNodes[i].m_iParent] || source.GetPivot() != m_aSourcePivots[i])
                return true;
        }

        return false;
    }

    protected IEntity GetReloadHandItem(ChimeraCharacter character)
    {
        CharacterControllerComponent controller = character.GetCharacterController();
        if (!controller || !controller.IsReloading())
            return null;

        EntitySlotInfo hand = controller.GetLeftHandPointInfo();
        if (!hand)
            return null;

        IEntity attached = hand.GetAttachedEntity();
        if (attached && attached.GetParent() == character)
            return attached;

        // Reload animations can attach a visual directly to the hand bone.
        TNodeId pivot = hand.GetNodeId();
        if (pivot == -1)
            return null;

        for (IEntity child = character.GetChildren(); child; child = child.GetSibling())
        {
            if (child.GetPivot() != pivot || !(child.GetFlags() & EntityFlags.VISIBLE))
                continue;

            VObject visual = child.GetVObject();
            if (visual && visual.ToMeshObject())
                return child;
        }

        return null;
    }

    protected bool HasTopologyChanged(ChimeraCharacter character, IEntity reloadHandItem)
    {
        PS_FirstPersonBodyBuilder probe = new PS_FirstPersonBodyBuilder(true);
        if (!probe.Build(character, reloadHandItem))
            return true;

        // every probe node standing for one here, and as many of them as there are here
        if (probe.m_aSources.Count() != m_aSources.Count() - m_Schema.m_iRemovedNodes)
            return true;

        array<int> matches = {};
        MatchNodes(probe, true, matches);
        if (matches.Contains(-1))
            return true;

        // the same things, one of them hanging somewhere else
        foreach (int j, PS_FirstPersonNode probeNode : probe.m_Schema.m_aNodes)
        {
            if (j == 0)
                continue;

            PS_FirstPersonNode node = m_Schema.m_aNodes[matches[j]];
            if (matches[probeNode.m_iParent] != node.m_iParent || probeNode.m_sPivot != node.m_sPivot)
                return true;
        }

        return false;
    }

    // a full schema from scratch, see PS_FirstPersonBodyBuilder
    protected bool Build(ChimeraCharacter character, IEntity reloadHandItem)
    {
        PS_FirstPersonBodyBuilder builder = new PS_FirstPersonBodyBuilder(false);
        if (!builder.Build(character, reloadHandItem))
            return false;

        m_Schema = builder.m_Schema;
        m_aSources = builder.m_aSources;
        m_aSkeletonSources = builder.m_aSkeletonSources;
        m_aSkeletonBones = builder.m_aSkeletonBones;
        m_aSkeletonRemoved.Clear();
        m_aSkeletonRemoved.Resize(m_aSkeletonSources.Count());
        m_Character = character;
        m_Scene = builder.m_Scene;
        m_ReloadHandItem = reloadHandItem;
        return true;
    }
}
