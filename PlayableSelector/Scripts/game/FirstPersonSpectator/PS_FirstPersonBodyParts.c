// The body as built on the watcher: a part per schema node, with its bones bound to the frame's matrices.
// PS_FirstPersonBody builds it from the stream's schema and poses it every frame.
//------------------------------------------------------------------------------------------------
class PS_FirstPersonBodyPartClass : GenericEntityClass
{
}

// a mesh and nothing else - no controller, physics or inventory
class PS_FirstPersonBodyPart : GenericEntity
{
}

class PS_FirstPersonBodyRig
{
    PS_FirstPersonBodyPart m_Part;
    ref PS_FirstPersonNode m_SpawnedFor;         // the node its part was made for, see SpawnRig
    SCR_CollimatorControllerComponent m_Collimator;         // ours, ROLE_COLLIMATOR only
    ref array<int> m_aBones = {};           // bone ids on the part
    ref array<int> m_aMatrices = {};        // their pose in a decoded frame
    ref array<vector> m_aBindInverse = {};  // four per bone
    ref array<string> m_aBoneNames = {};    // per bone, to find it again in another schema
    bool m_bModelSpace;                     // poses are final model space matrices, see PS_FirstPersonSchema
    ref array<int> m_aBodyMeshes = {};      // skin submeshes on a body part, see PS_FirstPersonBodyMeshes
    ref array<int> m_aBodyMeshesShown = {};
    /*
        Its node was dropped by a delta. Hidden and never posed; its part, if it has one, is shown again when
        a later delta gives the index to a node with the same mesh, see PS_FirstPersonBodyParts::ReconcileBody.
    */
    bool m_bRemoved;
    int m_iParent = -1;                     // where it was attached, see AttachPart
    string m_sPivot;
    int m_iSkeleton = -1;                   // what its bones were bound to, see SetUpRigs
}

class PS_FirstPersonBodyParts
{
    protected static const ResourceName PART_FADED_PREFAB = "{6F0BAC1E00000050}Prefabs/FirstPersonSpectator/PS_FirstPersonBodyPart_Faded.et";
    protected static const ResourceName PART_COLLIMATOR_PREFAB = "{6F0BAC1E00000051}Prefabs/FirstPersonSpectator/PS_FirstPersonBodyPart_Collimator.et";

    ref array<ref PS_FirstPersonBodyRig> m_aRigs = {};      // by schema node
    int m_iBuiltEpoch = -1;
    int m_iBuiltLineage = -1;
    int m_iBlendStamp;                              // moved on every present, see BlendShared

    // the schema being built, set by BuildBody and ReconcileBody
    protected PS_FirstPersonSchema m_Schema;
    protected int m_iEpoch;

    // per skeleton of the schema built, its bone names off our own part, see ResolveBones
    protected ref array<ref array<string>> m_aSkeletonBones = {};
    protected ref array<int> m_aUpdateOrder = {};   // live nodes, parents first, see UpdateOrder

    protected int m_iNextBodyMeshCheck;
    protected ref array<bool> m_aBodyMeshesVisible = {};

    // bone poses blended in this present, by matrix index: clothes and gear share the body's skeleton
    protected ref array<vector> m_aBlendedPoses = {};
    protected ref array<int> m_aBlendedStamps = {};

    // no inverse: a bone scaled to nothing, or a part not posed yet
    static bool IsSingular(vector m[4])
    {
        return Math.AbsFloat(vector.Dot(SCR_Math3D.Cross(m[0], m[1]), m[2])) < 0.00000001;
    }

    // a part can go with something else - the vehicle the body rode on, deleted
    bool AreRigsValid()
    {
        foreach (PS_FirstPersonBodyRig rig : m_aRigs)
        {
            if (!rig.m_bRemoved && (!rig.m_Part || rig.m_Part.IsDeleted()))
                return false;
        }

        return true;
    }

    void UpdateParts()
    {
        foreach (int n : m_aUpdateOrder)
        {
            if (n < m_aRigs.Count() && m_aRigs[n].m_Part)
                m_aRigs[n].m_Part.Update();
        }
    }

    // SetBoneMatrix offsets the bone from its bind pose, so the bind pose is divided out first
    // isShared: t is this present's own, so a pose another rig already blended is taken as it is
    void PoseBones(PS_FirstPersonBodyRig rig, PS_FirstPersonFrame a, PS_FirstPersonFrame b, float t, bool isShared)
    {
        if (rig.m_aBones.IsEmpty() || rig.m_aMatrices.Count() != rig.m_aBones.Count())
            return;

        Animation animation = rig.m_Part.GetAnimation();
        if (!animation)
            return;

        if (rig.m_bModelSpace)
        {
            PoseBonesModelSpace(rig, animation, a, b, t);
            return;
        }

        for (int i = 0, count = rig.m_aBones.Count(); i < count; i++)
        {
            vector pose[4], bindInverse[4], offset[4];
            if (isShared)
                BlendShared(a, b, rig.m_aMatrices[i], t, pose);
            else
                PS_FirstPersonWire.Blend(a, b, rig.m_aMatrices[i], t, pose);

            int at = i * 4;
            bindInverse[0] = rig.m_aBindInverse[at];
            bindInverse[1] = rig.m_aBindInverse[at + 1];
            bindInverse[2] = rig.m_aBindInverse[at + 2];
            bindInverse[3] = rig.m_aBindInverse[at + 3];

            Math3D.MatrixMultiply4(bindInverse, pose, offset);
            animation.SetBoneMatrix(rig.m_Part, rig.m_aBones[i], offset);
        }
    }

    protected void BlendShared(PS_FirstPersonFrame a, PS_FirstPersonFrame b, int matrix, float t, out vector pose[4])
    {
        if (matrix >= m_aBlendedStamps.Count())
        {
            m_aBlendedStamps.Resize(matrix + 1);
            m_aBlendedPoses.Resize((matrix + 1) * 4);
        }

        int at = matrix * 4;
        if (m_aBlendedStamps[matrix] == m_iBlendStamp)
        {
            pose[0] = m_aBlendedPoses[at];
            pose[1] = m_aBlendedPoses[at + 1];
            pose[2] = m_aBlendedPoses[at + 2];
            pose[3] = m_aBlendedPoses[at + 3];
            return;
        }

        PS_FirstPersonWire.Blend(a, b, matrix, t, pose);
        m_aBlendedPoses[at] = pose[0];
        m_aBlendedPoses[at + 1] = pose[1];
        m_aBlendedPoses[at + 2] = pose[2];
        m_aBlendedPoses[at + 3] = pose[3];
        m_aBlendedStamps[matrix] = m_iBlendStamp;
    }

    /*
        A model space pose is turned into offsets bone by bone, parents first (the mesh's bone order), each
        against where its parent has already put it, so a parent's motion is not applied twice.
    */
    protected void PoseBonesModelSpace(PS_FirstPersonBodyRig rig, Animation animation, PS_FirstPersonFrame a, PS_FirstPersonFrame b, float t)
    {
        vector identity[4];
        Math3D.MatrixIdentity4(identity);
        foreach (int resetBone : rig.m_aBones)
            animation.SetBoneMatrix(rig.m_Part, resetBone, identity);
        rig.m_Part.Update();

        for (int i = 0, count = rig.m_aBones.Count(); i < count; i++)
        {
            vector pose[4], current[4], currentInverse[4], offset[4];
            PS_FirstPersonWire.Blend(a, b, rig.m_aMatrices[i], t, pose);
            if (!animation.GetBoneMatrix(rig.m_aBones[i], current) || IsSingular(current))
                continue;
            Math3D.MatrixGetInverse4(current, currentInverse);
            Math3D.MatrixMultiply4(currentInverse, pose, offset);
            animation.SetBoneMatrix(rig.m_Part, rig.m_aBones[i], offset);
            rig.m_Part.Update();
        }
    }

    /*
        An equipment change keeps every part whose mesh is still worn, with its pose; only what is new is
        spawned. Rebuilt from scratch, every part spent a frame in its rest pose.
    */
    bool BuildBody(ChimeraCharacter target, PS_FirstPersonSchema schema, int epoch)
    {
        m_Schema = schema;
        m_iEpoch = epoch;
        array<ref PS_FirstPersonBodyRig> pool = {};
        // leaves first: a moved ancestor must not drag attached equipment through a wrong world transform
        for (int oldIndex = m_aRigs.Count() - 1; oldIndex >= 0; oldIndex--)
        {
            PS_FirstPersonBodyRig oldRig = m_aRigs[oldIndex];
            if (!oldRig.m_Part)
                continue;
            IEntity oldParent = oldRig.m_Part.GetParent();
            if (oldParent)
                oldParent.RemoveChild(oldRig.m_Part, false);
        }
        foreach (PS_FirstPersonBodyRig pooledRig : m_aRigs)
        {
            if (pooledRig.m_Part)
                pool.Insert(pooledRig);
        }

        m_aRigs.Clear();
        m_iBuiltEpoch = -1;
        m_iBuiltLineage = -1;

        bool isBuilt = BuildFromPool(target, pool);

        // what the new equipment no longer has; whatever else hangs on it (a PiP camera) is not ours
        foreach (PS_FirstPersonBodyRig leftover : pool)
        {
            ReleaseChildren(leftover.m_Part, false);
            delete leftover.m_Part;
        }

        return isBuilt;
    }

    // let go of what hangs on a part, where it is; keepParts leaves our own parts on it
    protected static void ReleaseChildren(IEntity part, bool keepParts)
    {
        IEntity child = part.GetChildren();
        while (child)
        {
            IEntity next = child.GetSibling();
            if (!keepParts || !PS_FirstPersonBodyPart.Cast(child))
                part.RemoveChild(child, true);

            child = next;
        }
    }

    protected PS_FirstPersonBodyRig TakeFromPool(notnull array<ref PS_FirstPersonBodyRig> pool, PS_FirstPersonNode node)
    {
        foreach (int i, PS_FirstPersonBodyRig rig : pool)
        {
            if (rig.m_Part && rig.m_SpawnedFor.IsSameMesh(node))
            {
                pool.RemoveOrdered(i);
                return rig;
            }
        }

        return null;
    }

    protected PS_FirstPersonBodyRig CreateRemovedRig()
    {
        PS_FirstPersonBodyRig rig = new PS_FirstPersonBodyRig();
        rig.m_bRemoved = true;
        return rig;
    }

    protected bool BuildFromPool(ChimeraCharacter target, notnull array<ref PS_FirstPersonBodyRig> pool)
    {
        m_aSkeletonBones.Clear();
        for (int s = 0; s < m_Schema.m_aBoneCounts.Count(); s++)
        {
            m_aSkeletonBones.Insert(null);
        }

        BaseWorld world = target.GetWorld();
        EntitySpawnParams params = new EntitySpawnParams();
        params.TransformMode = ETransformMode.WORLD;
        target.GetWorldTransform(params.Transform);

        // a watcher that joined after a delta builds the dropped nodes too, as places kept for their index
        array<int> changed = {};
        foreach (int i, PS_FirstPersonNode node : m_Schema.m_aNodes)
        {
            if (node.m_bRemoved)
            {
                m_aRigs.Insert(CreateRemovedRig());
                continue;
            }

            PS_FirstPersonBodyRig rig = TakeFromPool(pool, node);
            if (rig)
                ShowRig(rig);
            else
                rig = SpawnRig(node, world, params);

            if (!rig)
                return false;

            m_aRigs.Insert(rig);
            changed.Insert(i);
        }

        if (!SetUpRigs(changed))
            return false;

        m_iBuiltEpoch = m_iEpoch;
        m_iBuiltLineage = m_Schema.m_iLineage;
        m_iNextBodyMeshCheck = 0;
        return true;
    }

    /*
        A delta on the schema the body was built for. Nodes keep their indices (PS_FirstPersonSchema::ApplyDelta),
        so only what it touched changes: a dropped node is hidden, a moved one rehung, a new one spawned - or,
        at a dropped index, the part already there is shown again (the sender reuses an index only for the
        same mesh). False when the body can not follow it; it is then built whole.
    */
    bool ReconcileBody(ChimeraCharacter target, PS_FirstPersonSchema schema, int epoch)
    {
        m_Schema = schema;
        m_iEpoch = epoch;

        while (m_aSkeletonBones.Count() < m_Schema.m_aBoneCounts.Count())
        {
            m_aSkeletonBones.Insert(null);
        }

        BaseWorld world = target.GetWorld();
        EntitySpawnParams params = new EntitySpawnParams();
        params.TransformMode = ETransformMode.WORLD;
        target.GetWorldTransform(params.Transform);

        array<int> changed = {};
        foreach (int i, PS_FirstPersonNode node : m_Schema.m_aNodes)
        {
            PS_FirstPersonBodyRig rig = null;
            if (i < m_aRigs.Count())
                rig = m_aRigs[i];

            if (node.m_bRemoved)
            {
                if (!rig)
                    m_aRigs.Insert(CreateRemovedRig());
                else if (!rig.m_bRemoved)
                    DropRig(rig);

                continue;
            }

            // dropped and taken again within one delta, by another mesh, it is made anew below
            bool isSameMesh = rig && rig.m_SpawnedFor && rig.m_SpawnedFor.IsSameMesh(node);
            if (rig && !rig.m_bRemoved && isSameMesh)
            {
                if (rig.m_iParent != node.m_iParent || rig.m_sPivot != node.m_sPivot || rig.m_iSkeleton != node.m_iSkeleton)
                    changed.Insert(i);

                continue;
            }

            // a dropped index is taken again by the same mesh, or by another, whose part is made anew
            bool isSamePart = isSameMesh && rig.m_Part && !rig.m_Part.IsDeleted();
            if (rig && !isSamePart && rig.m_Part && !rig.m_Part.IsDeleted())
            {
                // the old part is posed by nothing any more: gone before its replacement goes in
                // what hangs on it is let go, not deleted: dropped parts kept for their own index, see BuildBody
                ReleaseChildren(rig.m_Part, false);
                delete rig.m_Part;
            }

            if (isSamePart)
            {
                ShowRig(rig);
            }
            else
            {
                PS_FirstPersonBodyRig spawned = SpawnRig(node, world, params);
                if (!spawned)
                    return false;

                if (rig)
                    m_aRigs[i] = spawned;
                else
                    m_aRigs.Insert(spawned);
            }

            changed.Insert(i);
        }

        if (!SetUpRigs(changed))
            return false;

        m_iBuiltEpoch = m_iEpoch;
        m_iNextBodyMeshCheck = 0;
        return true;
    }

    protected void ShowRig(PS_FirstPersonBodyRig rig)
    {
        rig.m_bRemoved = false;
        rig.m_Part.SetFlags(EntityFlags.ACTIVE);
    }

    // kept where it is, hidden, for the index to be taken again
    protected void DropRig(PS_FirstPersonBodyRig rig)
    {
        rig.m_bRemoved = true;
        if (rig.m_Part)
            rig.m_Part.ClearFlags(EntityFlags.VISIBLE | EntityFlags.ACTIVE);
    }

    // attached once every part is there - after a move a node can hang on one with a later index - then bound
    protected bool SetUpRigs(notnull array<int> changed)
    {
        foreach (int index : changed)
        {
            AttachPart(m_aRigs[index], index, m_Schema.m_aNodes[index]);
        }

        foreach (int bound : changed)
        {
            PS_FirstPersonBodyRig rig = m_aRigs[bound];
            PS_FirstPersonNode node = m_Schema.m_aNodes[bound];
            rig.m_iSkeleton = node.m_iSkeleton;
            if (node.m_iSkeleton < 0)
            {
                ClearBones(rig);
                continue;
            }

            if (!ResolveBones(rig.m_Part, node.m_iSkeleton, node))
                return false;

            // a kept part keeps the bind matrices read when it was spawned, see RebindBones
            if (rig.m_aBones.IsEmpty())
                BindBones(rig, node.m_iSkeleton);
            else
                RebindBones(rig, node.m_iSkeleton);
        }

        UpdateOrder();
        return true;
    }

    // parents first, which node indices no longer are once something moved
    protected void UpdateOrder()
    {
        m_aUpdateOrder.Clear();
        if (m_aRigs.IsEmpty())
            return;

        m_aUpdateOrder.Insert(0);
        for (int at = 0; at < m_aUpdateOrder.Count(); at++)
        {
            int parent = m_aUpdateOrder[at];
            foreach (int n, PS_FirstPersonNode node : m_Schema.m_aNodes)
            {
                if (n > 0 && !node.m_bRemoved && node.m_iParent == parent)
                    m_aUpdateOrder.Insert(n);
            }
        }
    }

    // a part with its mesh and role, not attached or bound yet, see SetUpRigs
    protected PS_FirstPersonBodyRig SpawnRig(PS_FirstPersonNode node, BaseWorld world, EntitySpawnParams params)
    {
        PS_FirstPersonBodyPart part = SpawnPart(node.m_iRole, world, params);
        if (!part)
            return null;

        PS_FirstPersonBodyRig rig = new PS_FirstPersonBodyRig();
        rig.m_Part = part;
        rig.m_SpawnedFor = node;

        if (!node.m_Mesh.IsEmpty())
        {
            Resource resource = Resource.Load(node.m_Mesh);
            if (resource && resource.IsValid() && resource.GetResource())
            {
                VObject visualObject = resource.GetResource().ToVObject();
                if (visualObject)
                {
                    part.SetObject(visualObject, node.m_sRemap);
                    PS_FirstPersonBodyMeshes.Find(part, rig.m_aBodyMeshes, rig.m_aBodyMeshesShown);
                }
            }
        }

        // right under the eye - no LOD swaps of its own
        part.SetFixedLOD(0);
        part.ClearFlags(EntityFlags.VISIBLE);

        /*
            Updated by the engine every frame like real equipment. Otherwise only our own Update calls resolve
            a part, and what hangs on bones can be a frame off what the cameras see.
        */
        part.SetFlags(EntityFlags.ACTIVE);

        // what vanilla does to the player's own head and headgear in first person: cut out of the
        // picture, still casting its shadow on the weapon under it
        if (node.m_iRole == PS_FirstPersonNode.ROLE_FADED)
        {
            ParametricMaterialInstanceComponent material = ParametricMaterialInstanceComponent.Cast(part.FindComponent(ParametricMaterialInstanceComponent));
            if (material)
                material.SetUserAlphaTestParam(255);
        }

        if (node.m_iRole == PS_FirstPersonNode.ROLE_COLLIMATOR)
        {
            rig.m_Collimator = SCR_CollimatorControllerComponent.Cast(part.FindComponent(SCR_CollimatorControllerComponent));
            if (rig.m_Collimator)
                rig.m_Collimator.PS_HideBodyReticle();
        }

        return rig;
    }

    // a kept part that has no skeleton now: its bones back to rest, none posed
    protected void ClearBones(PS_FirstPersonBodyRig rig)
    {
        Animation animation = rig.m_Part.GetAnimation();
        if (animation)
        {
            vector identity[4];
            Math3D.MatrixIdentity4(identity);
            foreach (int bone : rig.m_aBones)
            {
                animation.SetBoneMatrix(rig.m_Part, bone, identity);
            }
        }

        rig.m_aBones.Clear();
        rig.m_aBoneNames.Clear();
        rig.m_aBindInverse.Clear();
        rig.m_aMatrices.Clear();
    }

    // the skin the real character's clothes and wounds hide, hidden on the body too
    void UpdateBodyMeshes(ChimeraCharacter target)
    {
        int now = System.GetTickCount();
        if (now < m_iNextBodyMeshCheck)
            return;

        m_iNextBodyMeshCheck = now + PS_FirstPersonBodyMeshes.CHECK_MS;
        if (!PS_FirstPersonBodyMeshes.Read(target, m_aBodyMeshesVisible))
            return;

        foreach (PS_FirstPersonBodyRig rig : m_aRigs)
        {
            if (rig.m_Part && !rig.m_aBodyMeshes.IsEmpty())
                PS_FirstPersonBodyMeshes.Apply(rig.m_Part, rig.m_aBodyMeshes, rig.m_aBodyMeshesShown, m_aBodyMeshesVisible);
        }
    }

    protected void AttachPart(PS_FirstPersonBodyRig rig, int index, PS_FirstPersonNode node)
    {
        PS_FirstPersonBodyPart part = rig.m_Part;
        rig.m_iParent = node.m_iParent;
        rig.m_sPivot = node.m_sPivot;
        if (index == 0)
        {
            part.ClearFlags(EntityFlags.PROXY);
            return;
        }

        // moved, or shown again at an index taken again
        IEntity oldParent = part.GetParent();
        if (oldParent)
            oldParent.RemoveChild(part, false);

        // AUTO_TRANSFORM keeps the local matrix, and a pooled or fresh part may still hold world coordinates
        vector identity[4];
        Math3D.MatrixIdentity4(identity);
        part.SetLocalTransform(identity);
        IEntity parent = m_aRigs[node.m_iParent].m_Part;
        TNodeId pivot = -1;
        if (!node.m_sPivot.IsEmpty() && parent.GetAnimation())
            pivot = parent.GetAnimation().GetBoneIndex(node.m_sPivot);

        parent.AddChild(part, pivot, EAddChildFlags.AUTO_TRANSFORM);

        /*
            Culled with its parent, like real equipment. On its own a skinned part is culled by its rest
            pose bounds, and a sleeve drops out of view once the arm moves far from that pose.
        */
        part.SetFlags(EntityFlags.PROXY);
    }

    /*
        A skeleton's bone names come from the first node using it - the character for the body's, the item
        for its own - whose mesh we load just as the sender has it. Checked against the sender's count and
        checksum: a mismatch would pose the wrong bones, so the build fails and the camera stream is used.
    */
    protected bool ResolveBones(PS_FirstPersonBodyPart part, int skeleton, PS_FirstPersonNode node)
    {
        if (m_aSkeletonBones[skeleton])
            return true;

        array<string> names = {};
        Animation animation = part.GetAnimation();
        if (animation)
            animation.GetBoneNames(names);

        // skeleton 0 is the watched character's body, see PS_FirstPersonBodyBuilder::Build
        if (skeleton == 0)
            PS_FirstPersonSchema.DropFaceBones(names);

        if (names.Count() != m_Schema.m_aBoneCounts[skeleton] || PS_FirstPersonSchema.HashBones(names) != m_Schema.m_aBoneHashes[skeleton])
        {
            PS_FirstPersonLog.Write(PS_FirstPersonLog.Watcher(), string.Format("skeleton %1 of %2 does not match the sender's (%3 bones here, %4 there), epoch %5", skeleton, node.m_Mesh, names.Count(), m_Schema.m_aBoneCounts[skeleton], m_iEpoch), LogLevel.WARNING);
            return false;
        }

        m_aSkeletonBones[skeleton] = names;
        return true;
    }

    // a kept part's bones already carry a pose, so their bind matrices stay the ones read when it was spawned
    protected void RebindBones(PS_FirstPersonBodyRig rig, int skeleton)
    {
        array<string> skeletonBones = m_aSkeletonBones[skeleton];
        rig.m_bModelSpace = m_Schema.m_aModelSpace[skeleton];
        rig.m_aMatrices.Clear();

        Animation animation = rig.m_Part.GetAnimation();
        vector identity[4];
        Math3D.MatrixIdentity4(identity);

        for (int i = rig.m_aBones.Count() - 1; i >= 0; i--)
        {
            if (skeletonBones.Find(rig.m_aBoneNames[i]) >= 0)
                continue;

            if (animation)
                animation.SetBoneMatrix(rig.m_Part, rig.m_aBones[i], identity);

            rig.m_aBones.RemoveOrdered(i);
            rig.m_aBoneNames.RemoveOrdered(i);

            for (int k = 3; k >= 0; k--)
                rig.m_aBindInverse.RemoveOrdered(i * 4 + k);
        }

        foreach (string name : rig.m_aBoneNames)
        {
            rig.m_aMatrices.Insert(m_Schema.GetBoneMatrixIndex(skeleton, skeletonBones.Find(name)));
        }
    }

    // the components a role needs exist only on prefabs; a plain part is just the entity
    protected PS_FirstPersonBodyPart SpawnPart(int role, BaseWorld world, EntitySpawnParams params)
    {
        ResourceName prefab;
        if (role == PS_FirstPersonNode.ROLE_FADED)
            prefab = PART_FADED_PREFAB;
        else if (role == PS_FirstPersonNode.ROLE_COLLIMATOR)
            prefab = PART_COLLIMATOR_PREFAB;

        if (!prefab.IsEmpty())
        {
            Resource resource = Resource.Load(prefab);
            if (resource && resource.IsValid())
            {
                PS_FirstPersonBodyPart fromPrefab = PS_FirstPersonBodyPart.Cast(GetGame().SpawnEntityPrefabLocal(resource, world, params));
                if (fromPrefab)
                    return fromPrefab;
            }

            PS_FirstPersonLog.Write(PS_FirstPersonLog.Watcher(), string.Format("could not spawn %1, the part goes without its components", prefab), LogLevel.WARNING);
        }

        return PS_FirstPersonBodyPart.Cast(GetGame().SpawnEntity(PS_FirstPersonBodyPart, world, params));
    }

    protected void BindBones(PS_FirstPersonBodyRig rig, int skeleton)
    {
        Animation animation = rig.m_Part.GetAnimation();
        if (!animation)
            return;

        array<string> skeletonBones = m_aSkeletonBones[skeleton];
        rig.m_bModelSpace = m_Schema.m_aModelSpace[skeleton];
        array<string> names = {};
        animation.GetBoneNames(names);
        foreach (string name : names)
        {
            int poseIndex = skeletonBones.Find(name);
            if (poseIndex < 0)
                continue;

            TNodeId bone = animation.GetBoneIndex(name);
            vector bind[4], bindInverse[4];
            if (!animation.GetBoneLocalMatrix(bone, bind))
                continue;

            Math3D.MatrixGetInverse4(bind, bindInverse);

            rig.m_aBones.Insert(bone);
            rig.m_aBoneNames.Insert(name);
            rig.m_aMatrices.Insert(m_Schema.GetBoneMatrixIndex(skeleton, poseIndex));
            for (int k = 0; k < 4; k++)
                rig.m_aBindInverse.Insert(bindInverse[k]);
        }
    }

    void Release()
    {
        // a PiP camera may still hang off a part; it belongs to its sight, not to us
        foreach (PS_FirstPersonBodyRig rig : m_aRigs)
        {
            if (rig.m_Part)
                ReleaseChildren(rig.m_Part, true);
        }

        if (!m_aRigs.IsEmpty() && m_aRigs[0].m_Part)
            SCR_EntityHelper.DeleteEntityAndChildren(m_aRigs[0].m_Part);

        m_aRigs.Clear();
        m_aUpdateOrder.Clear();
        m_iBuiltEpoch = -1;
        m_iBuiltLineage = -1;
    }
}
