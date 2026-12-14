// The real character, kept out of every camera while the body stands in for it, and the crew around it.
//------------------------------------------------------------------------------------------------
class PS_FirstPersonSourceHider
{
    protected ref array<IEntity> m_aHidden = {};
    protected ref array<int> m_aHiddenMasks = {};

    // other crew on the hidden turret, drawn on their own while it is hidden, see KeepCrewDrawn
    protected ref array<IEntity> m_aUnproxiedCrew = {};

    /*
        Walked every frame: the real character gains children while watched (a weapon drawn, a magazine
        swapped). Only meshes are hidden, so muzzle flashes and other particles stay where they are. The
        head goes too: equipment is drawn through its parent, so the body carries its own.
        Other characters on the turret are not in the body and stay the real ones, see KeepCrewDrawn.
    */
    void HideSource(IEntity entity, ChimeraCharacter target)
    {
        if (!entity)
            return;

        /*
            Every frame: a mask set once does not stay set, and the real weapon then drew over the body's.
            Particles (no mesh) stay.
        */
        VObject visualObject = entity.GetVObject();
        if (!visualObject || visualObject.ToMeshObject())
        {
            if (m_aHidden.Contains(entity))
                entity.SetCameraMask(0);
            else
            {
                m_aHiddenMasks.Insert(entity.SetCameraMask(0));
                m_aHidden.Insert(entity);
            }
        }

        IEntity child = entity.GetChildren();
        while (child)
        {
            // PS_FirstPersonBodyPart: the body itself, hung on the real turret
            if (!ChimeraCharacter.Cast(child) || child == target)
            {
                if (!PS_FirstPersonBodyPart.Cast(child))
                    HideSource(child, target);
            }
            else
            {
                KeepCrewDrawn(child);
            }

            child = child.GetSibling();
        }
    }

    /*
        A proxy is drawn through its parent, and with the real turret hidden a crewman sitting on it would
        go too - every other character in the vehicle vanished when the whole vehicle was the body. Drawn
        on its own while that lasts.
    */
    protected void KeepCrewDrawn(IEntity crew)
    {
        if ((crew.GetFlags() & EntityFlags.PROXY) == 0 || m_aUnproxiedCrew.Contains(crew))
            return;

        crew.ClearFlags(EntityFlags.PROXY);
        m_aUnproxiedCrew.Insert(crew);
    }

    // back to being drawn through the vehicle once off the hidden turret, or when the body goes
    void RestoreCrewProxies(IEntity scene)
    {
        for (int i = m_aUnproxiedCrew.Count() - 1; i >= 0; i--)
        {
            IEntity crew = m_aUnproxiedCrew[i];
            if (crew && !crew.IsDeleted())
            {
                if (scene && PS_FirstPersonSchema.IsUnder(crew, scene))
                    continue;

                // one who got out is drawn by the world now; as a proxy it would not be drawn at all
                if (crew.GetParent())
                    crew.SetFlags(EntityFlags.PROXY);
            }

            m_aUnproxiedCrew.RemoveOrdered(i);
        }
    }

    // A thrown or dropped item goes back to being rendered by the world.
    void RestoreDetachedSourceParts(ChimeraCharacter target, IEntity scene)
    {
        for (int i = m_aHidden.Count() - 1; i >= 0; i--)
        {
            IEntity entity = m_aHidden[i];
            if (entity && !entity.IsDeleted())
            {
                // still under the scene, and not inside another character, which HideSource does not enter
                IEntity ancestor = entity;
                while (ancestor && ancestor != scene && (ancestor == target || !ChimeraCharacter.Cast(ancestor)))
                    ancestor = ancestor.GetParent();

                if (ancestor == scene)
                    continue;

                int mask = entity.SetCameraMask(m_aHiddenMasks[i]);
                if (mask != 0)
                    entity.SetCameraMask(mask);
            }

            m_aHidden.RemoveOrdered(i);
            m_aHiddenMasks.RemoveOrdered(i);
        }
    }

    void RestoreSource()
    {
        RestoreCrewProxies(null);

        foreach (int i, IEntity entity : m_aHidden)
        {
            if (entity)
                entity.SetCameraMask(m_aHiddenMasks[i]);
        }

        m_aHidden.Clear();
        m_aHiddenMasks.Clear();
    }
}
