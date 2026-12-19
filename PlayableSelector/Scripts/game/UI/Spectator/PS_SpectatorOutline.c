class PS_SpectatorOutline
{
    protected static const float MIN_RANGE = 100.0;
    protected static const float MAX_RANGE = 2000.0;
    protected static const float RANGE_STEP = 100.0;
    protected static const float DEFAULT_RANGE = 1000.0;
    protected static const float OCCLUDED_OPACITY = 1.0;
    protected static const float FILL_OPACITY = 0.35;

    protected static const float QUERY_PERIOD_MS = 1000.0;
    protected static const float REGROUP_PERIOD_MS = 50.0;

    protected bool m_bEnabled;
    protected float m_fRange = DEFAULT_RANGE;
    protected ref array<IEntity> m_aEntities = {};
    protected IEntity m_IgnoredEntity;
    protected IEntity m_IgnoredVehicle;
    protected float m_fLastQueryTime;
    protected float m_fLastRegroupTime;

    // spectator faction lock, read once per query: only this faction is outlined
    protected bool m_bFactionLocked;
    protected FactionKey m_sLockedFaction;

    // one OutlineEntityGroup call paints one colour, so the cache is bucketed by it
    protected ref array<ref array<IEntity>> m_aGroups = {};
    protected ref array<int> m_aGroupColors = {};

    // mutated per entity to avoid allocating a Color every frame
    protected ref Color m_ColorScratch = Color.FromRGBA(230, 40, 40, 255);
    protected ref Color m_ColorDefault = Color.FromRGBA(230, 40, 40, 255);
    protected ref Color m_ColorDead = Color.FromRGBA(120, 120, 120, 255);
    // vehicles with no faction of their own, so they do not read as unknown infantry
    protected ref Color m_ColorVehicle = Color.FromRGBA(230, 170, 40, 255);

    void SetEnabled(bool enabled)
    {
        m_bEnabled = enabled;
    }

    void SetRange(float range)
    {
        if (range < MIN_RANGE)
            range = MIN_RANGE;
        if (range > MAX_RANGE)
            range = MAX_RANGE;

        float quantized = (int)(range / RANGE_STEP + 0.5) * RANGE_STEP;
        if (quantized == m_fRange)
            return;

        m_fRange = quantized;
        // the next query picks the new radius up immediately instead of on the 1 s clock
        m_fLastQueryTime = -QUERY_PERIOD_MS;
    }

    bool IsEnabled()
    {
        return m_bEnabled;
    }

    float GetRange()
    {
        return m_fRange;
    }

    // ignoredEntity is the character under the camera (first person target or lock), or null for a free camera - outlining it would fill the screen
    void Update(vector cameraPosition, IEntity ignoredEntity)
    {
        if (!m_bEnabled)
        {
            m_aEntities.Clear();
            return;
        }

        World world = GetGame().GetWorld();
        if (!world)
            return;

        m_IgnoredEntity = ignoredEntity;
        m_IgnoredVehicle = GetOccupiedVehicle(ignoredEntity);
        RefreshEntities(world, cameraPosition);

        OutlineGroups(world);
    }

    protected void OutlineGroups(notnull World world)
    {
        for (int groupIndex = m_aGroups.Count() - 1; groupIndex >= 0; groupIndex--)
        {
            array<IEntity> group = m_aGroups[groupIndex];

            for (int i = group.Count() - 1; i >= 0; i--)
            {
                if (!group[i] || IsIgnored(group[i]))
                    group.Remove(i);
            }

            if (group.IsEmpty())
            {
                m_aGroups.Remove(groupIndex);
                m_aGroupColors.Remove(groupIndex);
                continue;
            }

            m_ColorScratch.SetFromInt(m_aGroupColors[groupIndex]);
            world.OutlineEntityGroup(group, m_ColorScratch, OCCLUDED_OPACITY, FILL_OPACITY);
        }
    }

    protected void RefreshEntities(notnull World world, vector cameraPosition)
    {
        float now = GetGame().GetWorld().GetWorldTime();

        // a fresh list is always regrouped; otherwise regrouping runs on its own, much shorter clock
        if (now - m_fLastQueryTime >= QUERY_PERIOD_MS)
        {
            m_fLastQueryTime = now;

            m_aEntities.Clear();
            UpdateFactionLock();
            world.QueryEntitiesBySphere(cameraPosition, m_fRange, AddQueriedEntity, FilterQueriedEntity, EQueryEntitiesFlags.DYNAMIC);
        }
        else if (now - m_fLastRegroupTime < REGROUP_PERIOD_MS)
        {
            return;
        }

        m_fLastRegroupTime = now;
        RebuildGroups();
    }

    protected void RebuildGroups()
    {
        m_aGroups.Clear();
        m_aGroupColors.Clear();

        foreach (IEntity entity : m_aEntities)
        {
            AddToGroup(entity);
        }
    }

    protected void AddToGroup(IEntity entity)
    {
        int colorKey = GetEntityColor(entity).PackToInt();

        foreach (int index, int groupColor : m_aGroupColors)
        {
            if (groupColor == colorKey)
            {
                m_aGroups[index].Insert(entity);
                return;
            }
        }

        ref array<IEntity> group = new array<IEntity>();
        group.Insert(entity);

        m_aGroups.Insert(group);
        m_aGroupColors.Insert(colorKey);
    }

    protected bool FilterQueriedEntity(IEntity entity)
    {
        if (IsIgnored(entity))
            return false;

        if (ChimeraCharacter.Cast(entity))
        {
            // a body nobody is slotted into is a placeholder, not a player worth outlining
            if (!SCR_ChimeraCharacter.Cast(entity).PS_GetPlayable())
                return false;
        }
        else if (!Vehicle.Cast(entity))
        {
            return false;
        }

        return !m_bFactionLocked || IsOfLockedFaction(entity);
    }

    protected void UpdateFactionLock()
    {
        m_bFactionLocked = false;

        PS_GameModeCoop gameMode = PS_GameModeCoop.Cast(GetGame().GetGameMode());
        PS_PlayableManager playableManager = PS_PlayableManager.GetInstance();
        if (!gameMode || !playableManager || !gameMode.GetSpectatorFactionLock() || PS_FirstPersonAccess.IsPrivilegedLocal())
            return;

        m_bFactionLocked = true;
        int playerId = SCR_PlayerController.GetLocalPlayerId();
        m_sLockedFaction = playableManager.GetSlotFactionForPlayer(playerId);
        if (m_sLockedFaction.IsEmpty())
            m_sLockedFaction = playableManager.GetPlayerFactionKeyRemembered(playerId);
        if (m_sLockedFaction.IsEmpty())
        {
            // no faction to lock to: outline everyone, like the server's CanWatch allows
            m_bFactionLocked = false;
            return;
        }
    }

    protected bool IsOfLockedFaction(IEntity entity)
    {
        if (m_sLockedFaction.IsEmpty())
            return false;

        Vehicle vehicle = Vehicle.Cast(entity);
        if (vehicle)
            return !PS_SpectatorLabelIconVehicle.IsVehicleHiddenByLock_S(vehicle, m_sLockedFaction);

        Faction faction = GetEntityFaction(entity);
        return faction && faction.GetFactionKey() == m_sLockedFaction;
    }

    protected bool IsIgnored(IEntity entity)
    {
        return entity == m_IgnoredEntity || entity == m_IgnoredVehicle;
    }

    // outlining the vehicle we are sitting in paints the whole view, same as the character itself
    protected IEntity GetOccupiedVehicle(IEntity character)
    {
        ChimeraCharacter chimeraCharacter = ChimeraCharacter.Cast(character);
        if (!chimeraCharacter)
            return null;

        CompartmentAccessComponent compartmentAccess = chimeraCharacter.GetCompartmentAccessComponent();
        if (!compartmentAccess || !compartmentAccess.IsInCompartment())
            return null;

        BaseCompartmentSlot compartment = compartmentAccess.GetCompartment();
        if (!compartment || !compartment.GetOwner())
            return null;

        // a turret is a child of the vehicle rather than the vehicle itself
        return compartment.GetOwner().GetRootParent();
    }

    protected bool AddQueriedEntity(IEntity entity)
    {
        m_aEntities.Insert(entity);
        return true;
    }

    protected Color GetEntityColor(IEntity entity)
    {
        if (PS_FirstPersonAccess.IsDestroyed(entity))
            return m_ColorDead;

        Faction faction = GetEntityFaction(entity);
        if (!faction)
        {
            if (Vehicle.Cast(entity))
                return m_ColorVehicle;

            return m_ColorDefault;
        }

        m_ColorScratch.SetFromInt(faction.GetFactionColor().PackToInt());
        m_ColorScratch.SetA(1.0);
        return m_ColorScratch;
    }

    protected Faction GetEntityFaction(IEntity entity)
    {
        SCR_ChimeraCharacter character = SCR_ChimeraCharacter.Cast(entity);
        if (character)
            return character.GetFaction();

        FactionAffiliationComponent affiliation = FactionAffiliationComponent.Cast(entity.FindComponent(FactionAffiliationComponent));
        if (!affiliation)
            return null;

        Faction faction = affiliation.GetAffiliatedFaction();
        if (faction)
            return faction;

        // a vehicle is only affiliated once somebody boards it; until then it has nothing but its default key
        SCR_VehicleFactionAffiliationComponent vehicleAffiliation = SCR_VehicleFactionAffiliationComponent.Cast(affiliation);
        if (!vehicleAffiliation)
            return null;

        FactionKey defaultKey = vehicleAffiliation.GetDefaultFactionKey();
        if (defaultKey.IsEmpty())
            return null;

        FactionManager factionManager = GetGame().GetFactionManager();
        if (!factionManager)
            return null;

        return factionManager.GetFactionByKey(defaultKey);
    }
}
