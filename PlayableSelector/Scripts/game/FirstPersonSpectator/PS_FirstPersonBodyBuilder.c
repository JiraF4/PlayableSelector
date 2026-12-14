// What the body is made of right now: a schema of the character as it is, with the entities and bones
// behind it. The recorder keeps one and compares fresh ones against it, see PS_FirstPersonRecorder::Update.
//------------------------------------------------------------------------------------------------
class PS_FirstPersonBodyBuilder
{
    ref PS_FirstPersonSchema m_Schema;
    ref array<IEntity> m_aSources = {};               // one per node
    ref array<IEntity> m_aSkeletonSources = {};       // one per skeleton
    ref array<ref array<int>> m_aSkeletonBones = {};  // bone ids on the source, in schema order
    IEntity m_Scene;                                  // the character, or the turret branch around it

    /*
        Built only to compare against the schema in use (PS_FirstPersonRecorder::HasTopologyChanged): the tree,
        meshes and attachments, without material remaps and bone lists. The full build hitched every time.
    */
    protected bool m_bProbe;

    // CGS_CharacterCameraHandlerComponent.CGS_SlotsToHide, by name
    protected static const ref array<string> CGS_FADED_AREAS = {"CGS_EyeArea", "CGS_EarArea", "CGS_MaskArea", "CGS_NeckArea", "LoadoutJacketArea", "CGS_ExtraArea"};

    void PS_FirstPersonBodyBuilder(bool isProbe)
    {
        m_bProbe = isProbe;
    }

    bool Build(ChimeraCharacter character, IEntity reloadHandItem)
    {
        m_Schema = new PS_FirstPersonSchema();
        m_aSources.Clear();
        m_aSkeletonSources.Clear();
        m_aSkeletonBones.Clear();
        m_Scene = null;

        IEntity scene = PS_FirstPersonSchema.GetScene(character);

        Animation bodyAnimation = character.GetAnimation();
        if (!bodyAnimation)
            return false;

        array<string> bodyBones = {};
        if (!m_bProbe)
        {
            bodyAnimation.GetBoneNames(bodyBones);
            if (bodyBones.IsEmpty())
                return false;

            // all of them still match clothing against the body: the head is skinned to the face too
            array<string> streamedBones = {};
            streamedBones.Copy(bodyBones);
            PS_FirstPersonSchema.DropFaceBones(streamedBones);
            AddSkeleton(character, streamedBones);
        }

        // what the player's own first person fades: they come along only to be faded out, for the shadow they cast
        array<IEntity> faded = {};
        IEntity headCover;
        CharacterIdentityComponent identity = CharacterIdentityComponent.Cast(character.FindComponent(CharacterIdentityComponent));
        if (identity)
            faded.Insert(identity.GetHeadEntity());

        EquipedLoadoutStorageComponent loadout = EquipedLoadoutStorageComponent.Cast(character.FindComponent(EquipedLoadoutStorageComponent));
        if (loadout)
        {
            headCover = loadout.GetClothFromArea(LoadoutHeadCoverArea);
            faded.Insert(headCover);

            // CustomGearSlots fades its own slots and the jacket too; only with it loaded, it isn't a dependency
            if (CGS_FADED_AREAS[0].ToType())
            {
                foreach (string area : CGS_FADED_AREAS)
                {
                    faded.Insert(loadout.GetClothFromArea(area.ToType()));
                }
            }
        }

        array<IEntity> held = {};
        CharacterControllerComponent controller = character.GetCharacterController();
        if (controller)
        {
            held.Insert(controller.GetCurrentItemInHands());
            held.Insert(controller.GetRightHandItem());
            held.Insert(controller.GetAttachedGadgetAtLeftHandSlot());
        }

        // A magazine in the hand can still be assigned to its inventory slot.
        if (reloadHandItem)
            held.Insert(reloadHandItem);

        // skeleton 0 stays the body's, whatever the root - clothing is matched against it
        Gather(scene, -1, false, character, faded, headCover, held, bodyBones);

        if (m_aSources.IsEmpty() || m_aSources.Count() > PS_FirstPersonWire.MAX_NODES || m_Schema.GetStreamedMatrixCount() > PS_FirstPersonWire.MAX_MATRICES)
            return false;

        m_Schema.AssignSlots();
        m_Scene = scene;
        return true;
    }

    protected void Gather(IEntity entity, int parentIndex, bool faded, ChimeraCharacter character, array<IEntity> fadedRoots, IEntity headCover, array<IEntity> held, array<string> bodyBones)
    {
        if (!entity)
            return;

        // everything on them as well - goggles, a helmet's NVG - or it would hang in front of the eye
        if (fadedRoots.Contains(entity))
            faded = true;

        // goggles or a mask in a helmet's own slot fade with the helmet, as in vanilla's first person
        if (!faded && headCover && IsInSlotOf(entity, headCover))
            faded = true;

        if (parentIndex >= 0)
        {
            // other crew in the vehicle stay the real ones
            if (CameraBase.Cast(entity) || (ChimeraCharacter.Cast(entity) && entity != character))
                return;

            if (entity.GetFlags() & EntityFlags.EDITOR_ONLY)
                return;

            // pockets and backpacks: carried, not worn
            if (!held.Contains(entity) && IsStowed(entity))
                return;
        }

        // particles and other non meshes are left to the real entities
        VObject visualObject = entity.GetVObject();
        if (visualObject && !visualObject.ToMeshObject())
            return;

        PS_FirstPersonNode node = new PS_FirstPersonNode();
        node.m_iParent = parentIndex;
        if (visualObject)
            node.m_Mesh = visualObject.GetResourceName();

        if (parentIndex >= 0)
            node.m_sPivot = FindPivotName(entity);

        if (!m_bProbe)
            node.m_sRemap = GetMaterialRemap(entity, node.m_Mesh);

        if (faded)
            node.m_iRole = PS_FirstPersonNode.ROLE_FADED;
        else if (entity.FindComponent(SCR_CollimatorSightsComponent))
        {
            node.m_iRole = PS_FirstPersonNode.ROLE_COLLIMATOR;
        }

        int index = m_Schema.m_aNodes.Insert(node);
        m_aSources.Insert(entity);

        IEntity child = entity.GetChildren();
        while (child)
        {
            Gather(child, index, faded, character, fadedRoots, headCover, held, bodyBones);
            child = child.GetSibling();
        }

        // an empty holder is only kept when it leads to a mesh
        if (!visualObject && index == m_aSources.Count() - 1 && parentIndex >= 0)
        {
            m_Schema.m_aNodes.Remove(index);
            m_aSources.Remove(index);
            return;
        }

        if (!m_bProbe)
            node.m_iSkeleton = ResolveSkeleton(entity, character, bodyBones);
    }

    /*
        A prefab can put its own materials on the mesh - a collimator's glass, a camouflage variant - and
        the mesh alone comes with its defaults. Taken from the prefab, and only when the prefab is still
        what sets the mesh (a body's mesh, for one, is chosen by its identity).
    */
    protected string GetMaterialRemap(IEntity entity, ResourceName mesh)
    {
        ResourceName prefab = SCR_ResourceNameUtils.GetPrefabName(entity);
        if (prefab.IsEmpty() || mesh.IsEmpty())
            return string.Empty;

        ResourceName prefabMesh;
        string remap;
        if (SCR_Global.GetModelAndRemapFromResource(prefab, prefabMesh, remap) && prefabMesh == mesh)
            return remap;

        if (entity.FindComponent(BaseLoadoutClothComponent))
            return GetWornMaterialRemap(entity, prefab, mesh);

        return string.Empty;
    }

    /*
        Worn clothing has the cloth's own model, and its WornMaterialsOverride replaces that model's materials
        in order. A model can even come without its default material, which leaves the body's part unseen.
    */
    protected string GetWornMaterialRemap(IEntity entity, ResourceName prefab, ResourceName mesh)
    {
        Resource resource = Resource.Load(prefab);
        if (!resource || !resource.IsValid())
            return string.Empty;

        BaseContainerList components = resource.GetResource().ToBaseContainer().GetObjectArray("components");
        if (!components)
            return string.Empty;

        for (int c = 0; c < components.Count(); c++)
        {
            BaseContainer cloth = components.Get(c);
            if (!cloth.GetClassName().ToType().IsInherited(BaseLoadoutClothComponent))
                continue;

            ResourceName worn, deflated;
            cloth.Get("WornModel", worn);
            cloth.Get("DeflatedModel", deflated);
            if (mesh != worn && mesh != deflated)
                return string.Empty;

            array<ResourceName> overrides = {};
            cloth.Get("WornMaterialsOverride", overrides);

            string materials[256];
            int count = Math.Min(entity.GetVObject().GetMaterials(materials), overrides.Count());
            string remap;
            for (int i = 0; i < count; i++)
            {
                if (!overrides[i].IsEmpty())
                    remap += string.Format("$remap '%1' '%2';", materials[i], overrides[i]);
            }

            return remap;
        }

        return string.Empty;
    }

    protected bool IsInSlotOf(IEntity entity, IEntity owner)
    {
        InventoryItemComponent item = InventoryItemComponent.Cast(entity.FindComponent(InventoryItemComponent));
        if (!item)
            return false;

        InventoryStorageSlot slot = item.GetParentSlot();
        if (!slot)
            return false;

        // a cloth's own slot (a mask on a bandana) has no storage, only the cloth component that made it
        GenericComponent cloth = GenericComponent.Cast(owner.FindComponent(BaseLoadoutClothComponent));
        if (cloth && slot.GetParentContainer() == cloth)
            return true;

        return slot.GetStorage() && slot.GetStorage().GetOwner() == owner;
    }

    protected bool IsStowed(IEntity entity)
    {
        InventoryItemComponent item = InventoryItemComponent.Cast(entity.FindComponent(InventoryItemComponent));
        if (!item)
            return false;

        InventoryStorageSlot slot = item.GetParentSlot();
        if (!slot)
            return false;

        BaseInventoryStorageComponent storage = slot.GetStorage();
        return storage && storage.GetPurpose() == EStoragePurpose.PURPOSE_DEPOSIT;
    }

    protected string FindPivotName(IEntity entity)
    {
        IEntity parent = entity.GetParent();
        if (!parent || !parent.GetAnimation())
            return string.Empty;

        TNodeId pivot = entity.GetPivot();
        Animation animation = parent.GetAnimation();

        array<string> names = {};
        animation.GetBoneNames(names);
        foreach (string name : names)
        {
            if (animation.GetBoneIndex(name) == pivot)
                return name;
        }

        return string.Empty;
    }

    /*
        Clothing is skinned to the body, and its own Animation only ever reports the reference pose - so
        a mesh whose bones all exist on the body takes the body's. Anything else (a weapon's bolt and
        trigger) is read from its own animation.
    */
    protected int ResolveSkeleton(IEntity entity, ChimeraCharacter character, array<string> bodyBones)
    {
        if (entity == character)
            return 0;

        Animation animation = entity.GetAnimation();
        if (!animation)
            return -1;

        array<string> names = {};
        animation.GetBoneNames(names);
        if (names.IsEmpty())
            return -1;

        // only what the character wears - a vehicle part with a bone named like one of the body's is its own
        if (PS_FirstPersonSchema.IsUnder(entity, character))
        {
            int matched;
            foreach (string name : names)
            {
                if (bodyBones.Contains(name))
                    matched++;
            }

            // clothing is skinned to the body even with bones it lacks, like an old export's face rig; a watch has none of them
            if (matched == names.Count() || (matched > 0 && entity.FindComponent(BaseLoadoutClothComponent)))
                return 0;
        }

        return AddSkeleton(entity, names);
    }

    protected int AddSkeleton(IEntity source, array<string> names)
    {
        array<int> ids = {};
        Animation animation = source.GetAnimation();
        foreach (string name : names)
        {
            ids.Insert(animation.GetBoneIndex(name));
        }

        m_aSkeletonSources.Insert(source);
        m_aSkeletonBones.Insert(ids);
        m_Schema.m_aModelSpace.Insert(source.FindComponent(BaseProcAnimComponent) != null);
        m_Schema.m_aBoneHashes.Insert(PS_FirstPersonSchema.HashBones(names));
        return m_Schema.m_aBoneCounts.Insert(names.Count());
    }

    // OP_SKELETON with the bones as they are now, their baseline
    void WriteSkeleton(int skeleton, notnull array<int> ints)
    {
        ints.Insert(PS_FirstPersonSchema.OP_SKELETON);
        if (m_Schema.m_aModelSpace[skeleton])
            ints.Insert(1);
        else
            ints.Insert(0);

        ints.Insert(m_Schema.m_aBoneCounts[skeleton]);
        ints.Insert(m_Schema.m_aBoneHashes[skeleton]);

        Animation animation = m_aSkeletonSources[skeleton].GetAnimation();
        foreach (int bone : m_aSkeletonBones[skeleton])
        {
            vector boneTransform[4];
            PS_FirstPersonRecorder.ReadBone(animation, bone, m_Schema.m_aModelSpace[skeleton], boneTransform);
            PS_FirstPersonWire.PackMatrix(boneTransform, ints);
        }
    }
}
