//! Extra state of the spectated player that can not be derived from the camera transform alone.
enum PS_EFirstPersonStateFlags
{
    ADS                 = 1,
    THIRD_PERSON        = 2,
    IN_VEHICLE          = 4,
    UNCONSCIOUS         = 8,
    // Camera transform is local to the weapon hand bone rather than to the character.
    RELATIVE_TO_HAND    = 16,
    // Camera transform is in world space - the player had no character to anchor it to.
    WORLD_SPACE         = 32,
    // Magnified optics render as the flat 2D overlay on the player's machine rather than as PiP.
    SCOPE_2D            = 64,
    // Binoculars are raised. Their optic is a gadget, not a weapon sight.
    BINOCULARS          = 128,
    // The player is looking at their map: the watcher's map opens over the stream to match.
    MAP_OPEN            = 256,
    // Vanilla's near depth of field is on for the player: weapon up, no gadget, not inspecting.
    NEAR_DOF            = 512
}

[ComponentEditorProps(category: "GameScripted/Character", description: "Streams a player's first person view to spectators", color: "0 0 255 255", icon: HYBRID_COMPONENT_ICON)]
class PS_FirstPersonSpectatorComponentClass : ScriptComponentClass
{
}

/*
    First person spectate. A remote character's camera is not simulated on other machines - sway, recoil,
    ADS transitions and sights FOV live on the owning client only - so instead of rebuilding that state we
    stream the real camera of the spectated player:

        target client  --(unreliable, ~60 Hz)-->  server  --(unreliable)-->  watcher client

    One instance lives on every player controller, so this class covers all three roles at once.
*/
class PS_FirstPersonSpectatorComponent : ScriptComponent
{
    protected static const int STREAM_PERIOD_MS = 16;       // ~60 Hz camera stream
    protected static const int INFO_PERIOD_MS = 250;        // low rate metadata (UI context, character id)
    protected static const int CMD_REGISTER_DELAY_MS = 500;
    protected static const int BODY_PERIOD_MS = 16;       // ~60 Hz full pose, as the camera stream
    protected static const int BODY_FALLBACK_MS = 50;     // capture from the timer when the HUD hook is silent

    // Bone the vanilla ADS camera is parented to, see CharacterCameraADS::m_iHandBoneIndex.
    protected static const string HAND_PROP_BONE = "righthandprop";

    // sights and zoom step ride in the high bits of the flags word, as index + 1 so that "none" is zero
    static const int SIGHTS_INDEX_SHIFT = 16;
    static const int ZOOM_INDEX_SHIFT = 24;
    protected static const int INDEX_MASK = 0xFF;

    static int PackIndex(int flags, int index, int shift)
    {
        return flags | (((index + 1) & INDEX_MASK) << shift);
    }

    static int UnpackIndex(int flags, int shift)
    {
        return ((flags >> shift) & INDEX_MASK) - 1;
    }

    // a turret answers through its controller, see PS_FirstPersonSpectatorView::ResolveSpectatedSights
    static BaseSightsComponent GetActiveSights(ChimeraCharacter character)
    {
        return GetSightsFor(character, GetTurretController(character));
    }

    // for callers that already hold the controller - walking the compartment chain is most of the cost
    static BaseSightsComponent GetSightsFor(ChimeraCharacter character, TurretControllerComponent turretController)
    {
        if (turretController)
            return turretController.GetCurrentSights();

        BaseWeaponManagerComponent weaponManager = GetWeaponManagerFor(character, turretController);
        if (!weaponManager)
            return null;

        return weaponManager.GetCurrentSights();
    }

    /*
        A turret is asked through its controller alone: IsSightADSActive() is cleared by an explicit call
        rather than by switching away, so a turret weapon last used in the sight keeps reporting ADS and
        would put the spectator in a sight the player left.
    */
    static bool IsInSights(ChimeraCharacter character, TurretControllerComponent turretController)
    {
        if (turretController)
            return turretController.GetCurrentSightsADS();

        BaseWeaponManagerComponent weaponManager = GetWeaponManagerFor(character, null);
        if (!weaponManager)
            return false;

        BaseWeaponComponent weapon = weaponManager.GetCurrentWeapon();
        return weapon && weapon.IsSightADSActive();
    }

    // shared: the streamed step index only means anything against the same list it was taken from
    static SCR_BaseVariableSightsFOVInfo GetZoomInfo(BaseSightsComponent sights)
    {
        if (!sights)
            return null;

        return SCR_BaseVariableSightsFOVInfo.Cast(sights.GetFOVInfo());
    }

    // a turret has its own while the character keeps carrying their rifle, which nobody is aiming with
    static BaseWeaponManagerComponent GetActiveWeaponManager(ChimeraCharacter character)
    {
        return GetWeaponManagerFor(character, GetTurretController(character));
    }

    static BaseWeaponManagerComponent GetWeaponManagerFor(ChimeraCharacter character, TurretControllerComponent turretController)
    {
        if (!character)
            return null;

        if (turretController)
            return turretController.GetWeaponManager();

        return character.GetWeaponManager();
    }

    // the binoculars optic hangs off a gadget rather than a weapon, so no sights index reaches it; taken
    // by type because the held gadget is local state on the owning machine, like the raised flag itself
    static SCR_2DOpticsComponent GetBinocularOptics(ChimeraCharacter character)
    {
        if (!character)
            return null;

        SCR_GadgetManagerComponent gadgetManager = SCR_GadgetManagerComponent.GetGadgetManager(character);
        if (!gadgetManager)
            return null;

        IEntity binoculars = gadgetManager.GetGadgetByType(EGadgetType.BINOCULARS);
        if (!binoculars)
            return null;

        return SCR_2DOpticsComponent.Cast(binoculars.FindComponent(SCR_2DOpticsComponent));
    }

    /*
        A turret station switches between sights of its own (day, wide, night) that are not the weapon's
        sights index, and the switch is not replicated: a proxy keeps reporting its default. The station is
        streamed as its place among the sights on the turret, the same list on every machine.
    */
    static void GetTurretSightsList(TurretControllerComponent turretController, notnull array<BaseSightsComponent> sights)
    {
        sights.Clear();
        if (!turretController || !turretController.GetTurretComponent())
            return;

        // the station's sights are child components of the turret component
        array<GenericComponent> components = {};
        turretController.GetTurretComponent().FindComponents(BaseSightsComponent, components);
        foreach (GenericComponent component : components)
        {
            BaseSightsComponent sight = BaseSightsComponent.Cast(component);
            if (sight)
                sights.Insert(sight);
        }
    }

    static int GetTurretSightsIndex(TurretControllerComponent turretController)
    {
        if (!turretController)
            return -1;

        array<BaseSightsComponent> sights = {};
        GetTurretSightsList(turretController, sights);
        return sights.Find(turretController.GetCurrentSights());
    }

    // null when the index does not name one, so the caller can fall back to the proxy's own idea
    static BaseSightsComponent GetTurretSightsAt(TurretControllerComponent turretController, int index)
    {
        if (index < 0)
            return null;

        array<BaseSightsComponent> sights = {};
        GetTurretSightsList(turretController, sights);
        if (!sights.IsIndexValid(index))
            return null;

        return sights[index];
    }

    static TurretControllerComponent GetTurretController(ChimeraCharacter character)
    {
        if (!character)
            return null;

        CompartmentAccessComponent access = character.GetCompartmentAccessComponent();
        if (!access)
            return null;

        BaseCompartmentSlot compartment = access.GetCompartment();
        if (!compartment)
            return null;

        return TurretControllerComponent.Cast(compartment.GetController());
    }

    protected SCR_PlayerController m_PlayerController;

    // --- spectated player side ---
    protected bool m_bIsStreaming;
    protected int m_iFrameSeq;
    protected string m_sLastSentContext;
    protected RplId m_LastSentCharId = RplId.Invalid();
    protected float m_fLastSentFocusFov;
    protected float m_fLastSentReticleScale;
    protected float m_fLastSentOpticBaseFov;
    protected ref PS_FirstPersonRecorder m_BodyRecorder;
    protected ref PS_FirstPersonOptic m_BodyOptic = new PS_FirstPersonOptic();
    protected int m_iBodySeq;
    protected int m_iLastBodyCapture;
    protected int m_iLastCameraSend;
    protected int m_iStatsFrameSeq;         // m_iFrameSeq when the stats window started
    protected bool m_bBodySending;        // frames are going out, and they carry the state: no camera stream
    protected string m_sBodySendState;    // logged on change: why frames are or are not going out

    // what goes out, logged every BODY_STATS_MS while streaming, see UpdateSenderStats
    protected static const int BODY_STATS_MS = 10000;
    protected int m_iBodyStatsStart;
    protected int m_iBodyStatsFrames;
    protected int m_iBodyStatsWords;
    protected int m_iBodyStatsInts;          // packed, 4 bytes each on the wire
    protected int m_iBodyStatsCaptureMs;     // script time capturing and sending, see CountBodyFrame
    protected int m_iBodyStatsSendMs;        // of it: SendBodyFrame
    protected static int s_iRelayStatsStart;   // server: the relay's stats, see ServerUpdateRelayStats
    protected static int s_iRelayedIn;
    protected static int s_iRelayedOut;
    protected static int s_iRelayedInInts;
    protected static int s_iRelayedOutInts;
    protected static int s_iCameraIn;
    protected static int s_iCameraOut;
    protected static const int CAMERA_FRAME_BYTES = 40;    // payload: position, angles, fov, flags, seq, player id
    protected static int s_iRelayMs;
    protected int m_iBodyStatsMaxWords;
    protected int m_iBodyStatsParts;
    protected int m_iBodyStatsLastFrame;
    protected int m_iBodyStatsMaxGap;     // longest between two frames sent: a hitch on this side
    protected int m_iBodyStatsLongGaps;   // over twice the period

    // --- server side ---
    protected ref array<int> m_aWatchers = {};      // players watching the owner of this component
    protected int m_iWatchedPlayerId = -1;          // player the owner of this component is watching
    protected bool m_bWatchedBySpectatorContext;
    protected bool m_bFactionLockWasEnabledWhenWatched;

    /*
        The owner's last full body schema and every delta on it since, in order, handed to a watcher that
        joins later (PS_FirstPersonSchema::ApplyDelta). The owner sends each once, when its equipment changes, not
        again for every watcher.
    */
    protected ref array<ref PS_FirstPersonSchemaPart> m_aSchemaParts = {};
    protected ref array<ref PS_FirstPersonSchemaPart> m_aIncomingSchemaParts = {};
    protected ref array<int> m_aWatchersAwaitingSchema = {};   // joined while one was coming in

    override void OnPostInit(IEntity owner)
    {
        super.OnPostInit(owner);
        m_PlayerController = SCR_PlayerController.Cast(owner);

        if (RplSession.Mode() == RplMode.Dedicated)
            return;

        GetGame().GetCallqueue().CallLater(RegisterCommands, CMD_REGISTER_DELAY_MS, false);
    }

    override void OnDelete(IEntity owner)
    {
        // the player id is already 0 here, so a watcher can't take itself off: the relays drop it, see RPC_Server_BodyFrame
        if (Replication.IsServer())
            ServerDropAllWatchers();

        GetGame().GetCallqueue().Remove(StreamCameraFrame);
        GetGame().GetCallqueue().Remove(StreamInfo);
        GetGame().GetCallqueue().Remove(RegisterCommands);

        if (IsOwnerLocal() && PS_FirstPersonSpectatorView.IsSpectateActive())
            PS_FirstPersonSpectatorView.GetInstance().Stop();

        super.OnDelete(owner);
    }

    protected bool IsOwnerLocal()
    {
        return GetGame().GetPlayerController() == GetOwner();
    }

    protected int GetOwnerPlayerId()
    {
        if (!m_PlayerController)
            return -1;

        return m_PlayerController.GetPlayerId();
    }

    protected static PS_FirstPersonSpectatorComponent FindByPlayerId(int playerId)
    {
        PlayerController pc = GetGame().GetPlayerManager().GetPlayerController(playerId);
        if (!pc)
            return null;

        return PS_FirstPersonSpectatorComponent.Cast(pc.FindComponent(PS_FirstPersonSpectatorComponent));
    }

    //------------------------------------------------------------------------------------------------
    // Chat commands - only the locally controlled player controller owns them
    //------------------------------------------------------------------------------------------------
    protected void RegisterCommands()
    {
        PlayerController localPC = GetGame().GetPlayerController();
        if (!localPC)
        {
            GetGame().GetCallqueue().CallLater(RegisterCommands, CMD_REGISTER_DELAY_MS, false);
            return;
        }

        if (localPC != GetOwner())
            return;

        SCR_ChatPanelManager chat = SCR_ChatPanelManager.GetInstance();
        if (!chat)
        {
            GetGame().GetCallqueue().CallLater(RegisterCommands, CMD_REGISTER_DELAY_MS, false);
            return;
        }

        ChatCommandInvoker specInv = chat.GetCommandInvoker("spec");
        if (specInv)
            specInv.Insert(OnSpecCommand);

        ChatCommandInvoker unspecInv = chat.GetCommandInvoker("unspec");
        if (unspecInv)
            unspecInv.Insert(OnUnspecCommand);
    }

    void OnSpecCommand(SCR_ChatPanel panel, string text)
    {
        if (!PS_FirstPersonAccess.IsPrivilegedLocal())
            return;

        string arg = text.Trim();
        if (arg.IsEmpty() || !PS_FirstPersonAccess.IsNumeric(arg))
        {
            ShowLocalMessage("#PS-FirstPerson_CommandUsage");
            return;
        }

        RequestSpectate(arg.ToInt(-1));
    }

    void OnUnspecCommand(SCR_ChatPanel panel, string text)
    {
        RequestStopSpectate();
    }

    void RequestSpectate(int targetPlayerId, bool enforceFactionLock = false)
    {
        if (targetPlayerId < 0)
            return;

        if (Replication.IsServer())
            RPC_Server_RequestSpectate(targetPlayerId, enforceFactionLock);
        else
            Rpc(RPC_Server_RequestSpectate, targetPlayerId, enforceFactionLock);
    }

    /*
        The list row has to reach a player even when the mission keeps first person spectating switched off,
        and a target outside this client's replication bubble has no local entity to read a place off. The
        server has every target, so it answers with theirs.
    */
    void RequestFlyTo(int targetPlayerId)
    {
        if (targetPlayerId < 1)
            return;

        if (Replication.IsServer())
            RPC_Server_RequestFlyTo(targetPlayerId);
        else
            Rpc(RPC_Server_RequestFlyTo, targetPlayerId);
    }

    //! Requests world coordinates for any playable entity (living or dead, player or AI) by RplId.
    void RequestFlyToPlayable(RplId playableId)
    {
        if (playableId == RplId.Invalid())
            return;

        if (Replication.IsServer())
            RPC_Server_RequestFlyToPlayable(playableId);
        else
            Rpc(RPC_Server_RequestFlyToPlayable, playableId);
    }

    //! Requests world coordinates for a kill feed card (victim death spot or killer position).
    void RequestFlyToKillEntry(int killIndex, bool flyToKiller)
    {
        if (killIndex < 0)
            return;

        if (Replication.IsServer())
            RPC_Server_RequestFlyToKillEntry(killIndex, flyToKiller);
        else
            Rpc(RPC_Server_RequestFlyToKillEntry, killIndex, flyToKiller);
    }

    // start can wait for the editor to close: no schema until the view has reset its target and takes packets
    void NotifySpectatorReady(int targetPlayerId)
    {
        if (Replication.IsServer())
            RPC_Server_SpectatorReady(targetPlayerId);
        else
            Rpc(RPC_Server_SpectatorReady, targetPlayerId);
    }

    [RplRpc(RplChannel.Reliable, RplRcver.Server)]
    protected void RPC_Server_SpectatorReady(int targetPlayerId)
    {
        if (targetPlayerId < 0 || targetPlayerId != m_iWatchedPlayerId)
            return;

        if (!IsEnabledByGameMode())
        {
            ServerStopWatching();
            SendOwnerNotification("#PS-FirstPerson_Disabled");
            SendOwnerSpectateStopped();
            return;
        }

        int watcherId = GetOwnerPlayerId();
        bool enforceFactionLock = !m_bWatchedBySpectatorContext || (IsSpectatorFactionLockNowEnabled() && !m_bFactionLockWasEnabledWhenWatched);
        if (watcherId < 0 || !CanWatch(watcherId, targetPlayerId, enforceFactionLock))
            return;

        PS_FirstPersonSpectatorComponent targetComp = FindByPlayerId(targetPlayerId);
        if (!targetComp)
        {
            ServerOnTargetLost();
            return;
        }

        targetComp.ServerAddWatcher(watcherId);
    }

    void RequestStopSpectate()
    {
        if (Replication.IsServer())
            RPC_Server_StopSpectate();
        else
            Rpc(RPC_Server_StopSpectate);
    }

    //------------------------------------------------------------------------------------------------
    //! Has the operator allowed first person spectating on this mission? Every server entry point asks,
    //! so switching it off mid-session stops the next request and the next frame alike.
    //! \return true when the game mode has the mode enabled
    static bool IsEnabledByGameMode()
    {
        PS_GameModeCoop gameMode = PS_GameModeCoop.Cast(GetGame().GetGameMode());
        if (!gameMode)
            return false;

        return gameMode.GetSpectatorFirstPerson();
    }

    //------------------------------------------------------------------------------------------------
    // Server: wiring watchers to targets
    //------------------------------------------------------------------------------------------------
    // the mode only makes sense once the game is running; before that nobody is a spectator yet
    protected static bool CanSpectate(int playerId)
    {
        PS_GameModeCoop gameMode = PS_GameModeCoop.Cast(GetGame().GetGameMode());
        if (!gameMode || gameMode.GetState() != SCR_EGameModeState.GAME)
            return false;

        return PS_FirstPersonAccess.IsSpectator(playerId);
    }

    static bool CanWatch(int watcherId, int targetPlayerId, bool enforceFactionLock = true)
    {
        PS_GameModeCoop gameMode = PS_GameModeCoop.Cast(GetGame().GetGameMode());
        if (!gameMode || !enforceFactionLock || !gameMode.IsSpectatorFactionLockEnabled() || !gameMode.GetSpectatorFirstPersonLock())
            return true;

        if (PS_FirstPersonAccess.IsPrivileged(watcherId))
            return true;

        PS_PlayableManager playableManager = PS_PlayableManager.GetInstance();
        if (!playableManager)
            return false;

        // a spectator has no slot to read a faction off, so theirs is the last one they held - which is
        // exactly what the spectator list gates on (PS_SpectatorMenu.SetCameraCharacter)
        FactionKey watcherFaction = playableManager.GetSlotFactionForPlayer(watcherId);
        if (watcherFaction.IsEmpty())
            watcherFaction = playableManager.GetPlayerFactionKeyRemembered(watcherId);

        if (watcherFaction.IsEmpty())
            return true;

        return watcherFaction == playableManager.GetSlotFactionForPlayer(targetPlayerId);
    }

    protected bool IsSpectatorFactionLockNowEnabled()
    {
        PS_GameModeCoop gameMode = PS_GameModeCoop.Cast(GetGame().GetGameMode());
        return gameMode && gameMode.IsSpectatorFactionLockEnabled() && gameMode.GetSpectatorFirstPersonLock();
    }

    [RplRpc(RplChannel.Reliable, RplRcver.Server)]
    protected void RPC_Server_RequestSpectate(int targetPlayerId, bool enforceFactionLock)
    {
        int watcherId = GetOwnerPlayerId();
        if (watcherId == -1)
        {
            PrintFormat("[PS_SpecLock] SERVER DENY watcher=%1 target=%2 reason=invalid watcher", watcherId, targetPlayerId);
            return;
        }

        if (!PS_FirstPersonAccess.IsPrivileged(watcherId) && !CanSpectate(watcherId))
        {
            PrintFormat("[PS_SpecLock] SERVER DENY watcher=%1 target=%2 reason=watcher is not spectator", watcherId, targetPlayerId);
            return;
        }

        // the operator owns the switch, and a request that arrives with it off changes nothing
        if (!IsEnabledByGameMode())
        {
            PrintFormat("[PS_SpecLock] SERVER DENY watcher=%1 target=%2 reason=first person disabled", watcherId, targetPlayerId);
            SendOwnerNotification("#PS-FirstPerson_Disabled");
            return;
        }

        if (targetPlayerId == watcherId)
        {
            PrintFormat("[PS_SpecLock] SERVER DENY watcher=%1 target=%2 reason=self target", watcherId, targetPlayerId);
            SendOwnerNotification("#PS-FirstPerson_SpectateSelfDenied");
            return;
        }

        PS_FirstPersonSpectatorComponent targetComp = FindByPlayerId(targetPlayerId);
        if (!targetComp)
        {
            PrintFormat("[PS_SpecLock] SERVER DENY watcher=%1 target=%2 reason=target component missing", watcherId, targetPlayerId);
            SendOwnerNotification("#PS-FirstPerson_NotConnected");
            return;
        }

        // they are in the spectator themselves, so there is no first person to watch from
        if (CanSpectate(targetPlayerId))
        {
            PrintFormat("[PS_SpecLock] SERVER DENY watcher=%1 target=%2 reason=target is spectator", watcherId, targetPlayerId);
            SendOwnerNotification("#PS-FirstPerson_NoSlot");
            return;
        }

        if (!CanWatch(watcherId, targetPlayerId, enforceFactionLock))
        {
            PrintFormat("[PS_SpecLock] SERVER DENY watcher=%1 target=%2 reason=faction check failed enforce=%3", watcherId, targetPlayerId, enforceFactionLock);
            SendOwnerNotification("#PS-FirstPerson_OtherFaction");
            return;
        }

        ServerStopWatching();

        m_iWatchedPlayerId = targetPlayerId;
        m_bWatchedBySpectatorContext = !enforceFactionLock;
        m_bFactionLockWasEnabledWhenWatched = IsSpectatorFactionLockNowEnabled();

        PlayerManager playerManager = GetGame().GetPlayerManager();
        string targetName = playerManager.GetPlayerName(targetPlayerId);

        vector targetPosition;
        IEntity targetEntity = playerManager.GetPlayerControlledEntity(targetPlayerId);
        if (targetEntity)
            targetPosition = targetEntity.GetOrigin();

		PrintFormat("[PS_SpecLock] SERVER ACCEPT watcher=%1 target=%2 enforceFactionLock=%3", watcherId, targetPlayerId, enforceFactionLock);

        if (IsOwnerLocal())
            RPC_Owner_SpectateStarted(targetPlayerId, targetName, targetPosition);
        else
            Rpc(RPC_Owner_SpectateStarted, targetPlayerId, targetName, targetPosition);
    }

    [RplRpc(RplChannel.Reliable, RplRcver.Server)]
    protected void RPC_Server_RequestFlyTo(int targetPlayerId)
    {
        int watcherId = GetOwnerPlayerId();
        if (watcherId == -1 || (!PS_FirstPersonAccess.IsPrivileged(watcherId) && !CanSpectate(watcherId)))
            return;

        // the same faction rule the stream applies, so the fallback cannot reach who the lock hides
        if (!CanWatch(watcherId, targetPlayerId, true))
        {
            SendOwnerNotification("#PS-FirstPerson_OtherFaction");
            return;
        }

        IEntity target = GetGame().GetPlayerManager().GetPlayerControlledEntity(targetPlayerId);
        if (!target)
            return;

        vector transform[4];
        target.GetWorldTransform(transform);

        if (IsOwnerLocal())
            RPC_Owner_FlyTo(transform[3], transform[2]);
        else
            Rpc(RPC_Owner_FlyTo, transform[3], transform[2]);
    }

    [RplRpc(RplChannel.Reliable, RplRcver.Server)]
    protected void RPC_Server_RequestFlyToPlayable(RplId playableId)
    {
        if (playableId == RplId.Invalid())
            return;

        int watcherId = GetOwnerPlayerId();
        if (watcherId == -1 || (!PS_FirstPersonAccess.IsPrivileged(watcherId) && !CanSpectate(watcherId)))
            return;

        IEntity target;
        FactionKey targetFaction;
        PS_PlayableManager playableManager = PS_PlayableManager.GetInstance();
        if (playableManager)
        {
            PS_PlayableContainer playable = playableManager.GetPlayableById(playableId);
            if (playable)
            {
                targetFaction = playable.GetFactionKey();
                PS_PlayableComponent playableComp = playable.GetPlayableComponent();
                if (playableComp)
                    target = playableComp.GetOwner();
            }
        }
        if (!target)
        {
            RplComponent rplComp = RplComponent.Cast(Replication.FindItem(playableId));
            if (rplComp)
                target = rplComp.GetEntity();
        }
        if (!target)
            return;

        if (targetFaction.IsEmpty())
        {
            SCR_ChimeraCharacter character = SCR_ChimeraCharacter.Cast(target);
            if (character)
                targetFaction = character.GetFactionKey();
        }

        PS_GameModeCoop gameMode = PS_GameModeCoop.Cast(GetGame().GetGameMode());
        if (gameMode && gameMode.IsSpectatorFactionLockEnabled() && !PS_FirstPersonAccess.IsPrivileged(watcherId) && playableManager)
        {
            FactionKey watcherFaction = playableManager.GetSlotFactionForPlayer(watcherId);
            if (watcherFaction.IsEmpty())
                watcherFaction = playableManager.GetPlayerFactionKeyRemembered(watcherId);
            if (!watcherFaction.IsEmpty() && targetFaction != watcherFaction)
            {
                SendOwnerNotification("#PS-FirstPerson_OtherFaction");
                return;
            }
        }

        vector transform[4];
        target.GetWorldTransform(transform);

        if (IsOwnerLocal())
            RPC_Owner_FlyTo(transform[3], transform[2]);
        else
            Rpc(RPC_Owner_FlyTo, transform[3], transform[2]);
    }

    [RplRpc(RplChannel.Reliable, RplRcver.Server)]
    protected void RPC_Server_RequestFlyToKillEntry(int killIndex, bool flyToKiller)
    {
        if (killIndex < 0)
            return;

        int watcherId = GetOwnerPlayerId();
        if (watcherId == -1 || (!PS_FirstPersonAccess.IsPrivileged(watcherId) && !CanSpectate(watcherId)))
            return;

        PS_KillListManager killMgr = PS_KillListManager.GetInstance();
        if (!killMgr)
            return;

        PS_KillInfo killInfo = killMgr.GetKillByIndex(killIndex);
        if (!killInfo)
            return;

        bool isValidKillerTarget = flyToKiller && killInfo.m_iKillerPlayerId > 0 && killInfo.m_iKillerPlayerId != killInfo.m_iVictimPlayerId;
        FactionKey targetFaction;
        int targetPlayerId = 0;
        if (isValidKillerTarget)
        {
            targetFaction = killInfo.m_sKillerFactionKey;
            targetPlayerId = killInfo.m_iKillerPlayerId;
        }
        else
        {
            targetFaction = killInfo.m_sVictimFactionKey;
            targetPlayerId = killInfo.m_iVictimPlayerId;
        }

        PS_PlayableManager playableManager = PS_PlayableManager.GetInstance();
        if (targetFaction == "-" || targetFaction.IsEmpty())
        {
            targetFaction = "";
            if (targetPlayerId > 0 && playableManager)
            {
                targetFaction = playableManager.GetSlotFactionForPlayer(targetPlayerId);
                if (targetFaction.IsEmpty())
                    targetFaction = playableManager.GetPlayerFactionKeyRemembered(targetPlayerId);
            }
        }

        PS_GameModeCoop gameMode = PS_GameModeCoop.Cast(GetGame().GetGameMode());
        if (gameMode && gameMode.IsSpectatorFactionLockEnabled() && !PS_FirstPersonAccess.IsPrivileged(watcherId) && playableManager)
        {
            FactionKey watcherFaction = playableManager.GetSlotFactionForPlayer(watcherId);
            if (watcherFaction.IsEmpty())
                watcherFaction = playableManager.GetPlayerFactionKeyRemembered(watcherId);
            if (!watcherFaction.IsEmpty() && targetFaction != watcherFaction)
            {
                SendOwnerNotification("#PS-FirstPerson_OtherFaction");
                return;
            }
        }

        PS_KillLocationData_S loc = killMgr.GetServerKillLocation_S(killIndex);
        bool hasPose = false;
        vector pos;
        vector forward = vector.Forward;

        if (isValidKillerTarget)
        {
            IEntity killerEntity;
            PlayerManager pm = GetGame().GetPlayerManager();
            if (pm)
                killerEntity = pm.GetPlayerControlledEntity(killInfo.m_iKillerPlayerId);

            if (!killerEntity && loc && loc.m_KillerPlayableId != RplId.Invalid() && playableManager)
            {
                if (playableManager.GetPlayerByPlayableRemembered(loc.m_KillerPlayableId) == killInfo.m_iKillerPlayerId)
                {
                    PS_PlayableContainer playable = playableManager.GetPlayableById(loc.m_KillerPlayableId);
                    if (playable && playable.GetPlayableComponent())
                        killerEntity = playable.GetPlayableComponent().GetOwner();
                }
            }

            if (killerEntity)
            {
                vector mat[4];
                killerEntity.GetWorldTransform(mat);
                pos = mat[3];
                forward = mat[2];
                hasPose = true;
            }
            else if (loc && loc.m_bHasKillerPos)
            {
                pos = loc.m_vKillerPos;
                forward = loc.m_vKillerForward;
                hasPose = true;
            }
        }
        else
        {
            if (loc && loc.m_bHasVictimPos)
            {
                pos = loc.m_vVictimPos;
                forward = loc.m_vVictimForward;
                hasPose = true;
            }
            else if (loc && loc.m_VictimPlayableId != RplId.Invalid() && playableManager)
            {
                PS_PlayableContainer playable = playableManager.GetPlayableById(loc.m_VictimPlayableId);
                if (playable && playable.GetPlayableComponent() && playable.GetPlayableComponent().GetOwner())
                {
                    vector mat[4];
                    playable.GetPlayableComponent().GetOwner().GetWorldTransform(mat);
                    pos = mat[3];
                    forward = mat[2];
                    hasPose = true;
                }
            }
        }

        if (!hasPose)
            return;

        if (IsOwnerLocal())
            RPC_Owner_FlyTo(pos, forward);
        else
            Rpc(RPC_Owner_FlyTo, pos, forward);
    }

    // the free camera is the one that moves; a stream owns its camera and the row must not pull it away
    [RplRpc(RplChannel.Reliable, RplRcver.Owner)]
    protected void RPC_Owner_FlyTo(vector position, vector forward)
    {
        CameraManager cameraManager = GetGame().GetCameraManager();
        if (!cameraManager)
            return;

        PS_ManualCameraSpectator camera = PS_ManualCameraSpectator.Cast(cameraManager.CurrentCamera());
        if (!camera || camera.IsFirstPersonActive())
            return;

        if (PS_AttachManualCameraObserverComponent.s_Instance && PS_AttachManualCameraObserverComponent.s_Instance.GetTarget())
            PS_AttachManualCameraObserverComponent.s_Instance.Detach();

        camera.SetLockEntity(null);
        camera.SetCameraBehindPosition(position, forward);
    }

    [RplRpc(RplChannel.Reliable, RplRcver.Server)]
    protected void RPC_Server_StopSpectate()
    {
        ServerStopWatching();
        SendOwnerSpectateStopped();
    }

    // the player we were watching is gone, so there is nobody left to detach from
    void ServerOnTargetLost()
    {

        m_iWatchedPlayerId = -1;
        m_bWatchedBySpectatorContext = false;
        m_bFactionLockWasEnabledWhenWatched = false;
        SendOwnerSpectateStopped();
    }

    protected void ServerStopWatching()
    {
        if (m_iWatchedPlayerId == -1)
            return;


        PS_FirstPersonSpectatorComponent targetComp = FindByPlayerId(m_iWatchedPlayerId);
        if (targetComp)
            targetComp.ServerRemoveWatcher(GetOwnerPlayerId());

        m_iWatchedPlayerId = -1;
        m_bWatchedBySpectatorContext = false;
        m_bFactionLockWasEnabledWhenWatched = false;
    }

    protected void ServerDropAllWatchers()
    {
        foreach (int watcherId : m_aWatchers)
        {
            PS_FirstPersonSpectatorComponent watcherComp = FindByPlayerId(watcherId);
            if (watcherComp)
                watcherComp.ServerOnTargetLost();
        }

        m_aWatchers.Clear();
        ServerClearSchema();
    }

    protected void ServerDropDisallowedWatchers(int targetPlayerId)
    {
        for (int i = m_aWatchers.Count() - 1; i >= 0; i--)
        {
            int watcherId = m_aWatchers[i];
            PS_FirstPersonSpectatorComponent watcherComp = FindByPlayerId(watcherId);
            bool enforceFactionLock = true;
            if (watcherComp && watcherComp.m_bWatchedBySpectatorContext && watcherComp.m_bFactionLockWasEnabledWhenWatched)
                enforceFactionLock = false;
            if (CanWatch(watcherId, targetPlayerId, enforceFactionLock))
                continue;

            if (watcherComp)
                watcherComp.ServerOnTargetLost();

            ServerRemoveWatcher(watcherId);
        }
    }

    void ServerAddWatcher(int watcherPlayerId)
    {
        if (m_aWatchers.Contains(watcherPlayerId))
            return;

        m_aWatchers.Insert(watcherPlayerId);

        // one coming in is newer than the one kept, and this watcher missed its head: it gets it whole
        if (!m_aIncomingSchemaParts.IsEmpty())
            m_aWatchersAwaitingSchema.Insert(watcherPlayerId);
        else
            ServerSendKeptSchema(watcherPlayerId);

        SetOwnerStreaming(true);    // also makes the client resend the metadata for the new watcher
    }

    void ServerRemoveWatcher(int watcherPlayerId)
    {
        m_aWatchers.RemoveItem(watcherPlayerId);
        m_aWatchersAwaitingSchema.RemoveItem(watcherPlayerId);
        if (m_aWatchers.IsEmpty())
        {
            ServerClearSchema();
            SetOwnerStreaming(false);
        }
    }

    // the owner builds a fresh one when streaming starts again, see RPC_Owner_SetStreaming
    protected void ServerClearSchema()
    {
        m_aSchemaParts.Clear();
        m_aIncomingSchemaParts.Clear();
        m_aWatchersAwaitingSchema.Clear();
    }

    protected void ServerSendKeptSchema(int watcherPlayerId)
    {
        PS_FirstPersonSpectatorComponent watcherComp = FindByPlayerId(watcherPlayerId);
        if (!watcherComp || m_aSchemaParts.IsEmpty())
            return;

        int ownerId = GetOwnerPlayerId();
        foreach (PS_FirstPersonSchemaPart part : m_aSchemaParts)
        {
            watcherComp.ServerForwardBodySchema(ownerId, part);
        }
    }

    //------------------------------------------------------------------------------------------------
    // Owner directed sends. On a listen server the owner is the server itself, and an RplRcver.Owner RPC
    // does not loop back to its own sender, so those cases are invoked directly.
    //------------------------------------------------------------------------------------------------
    protected void SetOwnerStreaming(bool enable)
    {
        if (IsOwnerLocal())
            RPC_Owner_SetStreaming(enable);
        else
            Rpc(RPC_Owner_SetStreaming, enable);
    }

    protected void SendOwnerNotification(string message)
    {
        if (IsOwnerLocal())
            RPC_Owner_Notification(message);
        else
            Rpc(RPC_Owner_Notification, message);
    }

    protected void SendOwnerSpectateStopped()
    {
        if (IsOwnerLocal())
            RPC_Owner_SpectateStopped();
        else
            Rpc(RPC_Owner_SpectateStopped);
    }

    /*
        Both carry who they are about. Dropping a watcher is immediate on the server, but whatever it has
        already put on the wire keeps coming - and one such frame landing after a switch would leave the
        sequence number sitting at the previous target's count, above anything the new one sends, so every
        frame after it reads as stale and the camera never moves again.
    */
    void ServerForwardCameraFrame(int fromPlayerId, vector position, vector angles, float fov, int flags, int seq)
    {
        if (IsOwnerLocal())
            RPC_Owner_CameraFrame(fromPlayerId, position, angles, fov, flags, seq);
        else
            Rpc(RPC_Owner_CameraFrame, fromPlayerId, position, angles, fov, flags, seq);
    }

    void ServerForwardInfo(int fromPlayerId, string context, RplId characterId, float focusFov, float reticleScale, float opticBaseFov)
    {
        if (IsOwnerLocal())
            RPC_Owner_Info(fromPlayerId, context, characterId, focusFov, reticleScale, opticBaseFov);
        else
            Rpc(RPC_Owner_Info, fromPlayerId, context, characterId, focusFov, reticleScale, opticBaseFov);
    }

    void ServerForwardBodySchema(int fromPlayerId, PS_FirstPersonSchemaPart part)
    {
        if (IsOwnerLocal())
            RPC_Owner_BodySchema(fromPlayerId, part.m_iEpoch, part.m_iBaseEpoch, part.m_iIndex, part.m_iCount, part.m_aInts, part.m_aStrings);
        else
            Rpc(RPC_Owner_BodySchema, fromPlayerId, part.m_iEpoch, part.m_iBaseEpoch, part.m_iIndex, part.m_iCount, part.m_aInts, part.m_aStrings);
    }

    void ServerForwardBodyFrame(int fromPlayerId, int epoch, int seq, int part, int parts, array<int> data)
    {
        if (IsOwnerLocal())
            RPC_Owner_BodyFrame(fromPlayerId, epoch, seq, part, parts, data);
        else
            Rpc(RPC_Owner_BodyFrame, fromPlayerId, epoch, seq, part, parts, data);
    }

    //------------------------------------------------------------------------------------------------
    // Spectated player: stream the real camera
    //------------------------------------------------------------------------------------------------
    [RplRpc(RplChannel.Reliable, RplRcver.Owner)]
    protected void RPC_Owner_SetStreaming(bool enable)
    {
        if (enable && !m_bIsStreaming)
            PS_FirstPersonLog.Write(PS_FirstPersonLog.Sender(), "streaming on");
        else if (!enable && m_bIsStreaming)
            PS_FirstPersonLog.Write(PS_FirstPersonLog.Sender(), "streaming off");

        if (!enable)
        {
            m_bIsStreaming = false;
            GetGame().GetCallqueue().Remove(StreamCameraFrame);
            GetGame().GetCallqueue().Remove(StreamInfo);
            return;
        }

        // sent again for every watcher that attaches, so drop the cache to force a full metadata resend
        m_sLastSentContext = string.Empty;
        m_LastSentCharId = RplId.Invalid();
        m_fLastSentFocusFov = 0;
        m_fLastSentReticleScale = 0;
        m_fLastSentOpticBaseFov = 0;

        // a later watcher gets the schema the server keeps; a first one needs one sent
        if (m_bIsStreaming)
            return;

        if (!m_BodyRecorder)
            m_BodyRecorder = new PS_FirstPersonRecorder();

        m_BodyRecorder.Invalidate();
        m_bIsStreaming = true;
        m_iBodyStatsStart = System.GetTickCount();
        m_iBodyStatsLastFrame = 0;
        m_iStatsFrameSeq = m_iFrameSeq;
        GetGame().GetCallqueue().CallLater(StreamCameraFrame, 0, true);    // every frame, paced in StreamCameraFrame
        GetGame().GetCallqueue().CallLater(StreamInfo, INFO_PERIOD_MS, true);
    }

    protected void StreamCameraFrame()
    {
        // on a grid, as the body: a repeating 16 ms timer rounds up to whole frames, 144 fps gave ~48 Hz
        int now = System.GetTickCount();
        if (now - m_iLastCameraSend < STREAM_PERIOD_MS)
            return;

        m_iLastCameraSend += STREAM_PERIOD_MS;
        if (now - m_iLastCameraSend >= STREAM_PERIOD_MS)
            m_iLastCameraSend = now;

        UpdateSenderStats(now);

        if (now - m_iLastBodyCapture > BODY_FALLBACK_MS)
            CaptureBodyFrame();

        // the watcher goes back to this the moment it comes again: death, third person, a failed capture
        if (m_bBodySending)
            return;

        ChimeraCharacter character = ChimeraCharacter.Cast(SCR_PlayerController.GetLocalControlledEntity());

        vector cameraTransform[4];
        float fov;
        if (!GetStreamedCameraTransform(cameraTransform, fov))
            return;

        TurretControllerComponent turretController = GetTurretController(character);
        CameraHandlerComponent cameraHandler = GetCameraHandler(character);
        int flags = BuildStateFlags(character, turretController, cameraHandler);

        // in a turret the camera belongs to the vehicle, not to anything held in the hand
        bool relativeToHand = (flags & PS_EFirstPersonStateFlags.ADS) != 0 && !turretController && IsADSCameraLive(cameraHandler);

        /*
            Streamed in the local space of an anchor the spectator also has: a remote character is drawn
            wherever the engine interpolated it to rather than where it was when this frame was captured,
            so a world space camera slides away from the weapon it looks through.
        */
        vector anchorTransform[4];
        if (GetCameraAnchorTransform(character, relativeToHand, anchorTransform))
        {
            if (relativeToHand)
                flags |= PS_EFirstPersonStateFlags.RELATIVE_TO_HAND;

            vector localTransform[4];
            Math3D.MatrixInvMultiply4(anchorTransform, cameraTransform, localTransform);
            Math3D.MatrixCopy(localTransform, cameraTransform);
        }
        else
        {
            flags |= PS_EFirstPersonStateFlags.WORLD_SPACE;
        }

        m_iFrameSeq++;

        vector angles = Math3D.MatrixToAngles(cameraTransform);

        if (Replication.IsServer())
            RPC_Server_CameraFrame(cameraTransform[3], angles, fov, flags, m_iFrameSeq);
        else
            Rpc(RPC_Server_CameraFrame, cameraTransform[3], angles, fov, flags, m_iFrameSeq);
    }

    //------------------------------------------------------------------------------------------------
    // Spectated player: stream the full pose for the watcher's body, see PS_FirstPersonBody
    //------------------------------------------------------------------------------------------------
    /*
        Called from the HUD update (PS_M_SCR_2DOpticsDisplay), once the character and its camera are final
        for the frame. From a timer, the bones and the eye could come from different stages and shake.
    */
    static void OnLocalFrameEnd()
    {
        PS_FirstPersonSpectatorComponent component = GetLocal();
        if (component)
            component.CaptureBodyFrame();
    }

    // this machine's own, on its player controller
    static PS_FirstPersonSpectatorComponent GetLocal()
    {
        PlayerController playerController = GetGame().GetPlayerController();
        if (!playerController)
            return null;

        return PS_FirstPersonSpectatorComponent.Cast(playerController.FindComponent(PS_FirstPersonSpectatorComponent));
    }

    protected void CaptureBodyFrame()
    {
        if (!m_bIsStreaming || !m_BodyRecorder)
            return;

        int now = System.GetTickCount();
        if (now - m_iLastBodyCapture < BODY_PERIOD_MS)
            return;

        // stopping is enough to hand the watcher back: the camera stream comes again, see StreamCameraFrame
        ChimeraCharacter character = ChimeraCharacter.Cast(SCR_PlayerController.GetLocalControlledEntity());
        PlayerCamera camera = PlayerCamera.Cast(GetStreamedCamera());
        IEntity anchor;
        if (!camera)
        {
            SetBodySendState(false, "no player camera");
            return;
        }

        if (!GetBodyAnchor(character, anchor, m_BodyOptic))
        {
            SetBodySendState(false, "not in first person");
            return;
        }

        // on a grid: set to now, a frame a little shorter than the period let only every other one through
        m_iLastBodyCapture += BODY_PERIOD_MS;
        if (now - m_iLastBodyCapture >= BODY_PERIOD_MS)
            m_iLastBodyCapture = now;

        int captureStart = System.GetTickCount();

        int flags = BuildStateFlags(character, GetTurretController(character), GetCameraHandler(character));
        bool isNewSchema;
        array<int> packet = {};
        if (!m_BodyRecorder.Capture(character, camera, anchor, m_BodyOptic, flags, isNewSchema, packet))
        {
            SetBodySendState(false, "capture failed");
            return;
        }

        SetBodySendState(true, "sending");
        if (isNewSchema)
        {
            LogBodySchema();
            SendBodySchema(m_BodyRecorder.GetSchemaParts());
        }

        int sendStart = System.GetTickCount();
        SendBodyFrame(m_BodyRecorder.GetEpoch(), packet);
        int captureEnd = System.GetTickCount();
        m_iBodyStatsSendMs += captureEnd - sendStart;
        m_iBodyStatsCaptureMs += captureEnd - captureStart;
    }

    protected void LogBodySchema()
    {
        PS_FirstPersonSchema schema = m_BodyRecorder.GetSchema();
        array<ref PS_FirstPersonSchemaPart> parts = m_BodyRecorder.GetSchemaParts();

        int ints, stringBytes;
        foreach (PS_FirstPersonSchemaPart part : parts)
        {
            ints += part.m_aInts.Count();
            foreach (string text : part.m_aStrings)
            {
                stringBytes += PS_FirstPersonSchemaPart.GetStringBytes(text);
            }
        }

        string sent = string.Format("%1 parts, ~%2 bytes (ints %3, strings ~%4)", parts.Count(), ints * 4 + stringBytes, ints * 4, stringBytes);
        string kind = "full";
        if (!parts.IsEmpty() && parts[0].m_iBaseEpoch >= 0)
            kind = string.Format("delta %1 on epoch %2", schema.m_iDeltas, parts[0].m_iBaseEpoch);

        PS_FirstPersonLog.Write(PS_FirstPersonLog.Sender(), string.Format("body schema epoch %1, %2: %3 nodes (%4 dropped), %5 skeletons, %6 bones, %7 baseline words; %8",
            m_BodyRecorder.GetEpoch(), kind, schema.m_aNodes.Count(), schema.m_iRemovedNodes, schema.m_aBoneCounts.Count(), schema.GetStreamedMatrixCount() - schema.m_aNodes.Count() + 1, schema.m_aBaseline.Count(), sent));
    }

    // sent once to the server; it relays the same to each watcher
    protected void CountBodyFrame(int words, int ints, int parts)
    {
        m_iBodyStatsFrames++;
        m_iBodyStatsWords += words;
        m_iBodyStatsInts += ints;
        m_iBodyStatsParts += parts;
        if (words > m_iBodyStatsMaxWords)
            m_iBodyStatsMaxWords = words;

        int now = System.GetTickCount();
        if (m_iBodyStatsLastFrame != 0)
        {
            int gap = now - m_iBodyStatsLastFrame;
            if (gap > m_iBodyStatsMaxGap)
                m_iBodyStatsMaxGap = gap;

            if (gap > 2 * BODY_PERIOD_MS)
                m_iBodyStatsLongGaps++;
        }

        m_iBodyStatsLastFrame = now;
    }

    protected void UpdateSenderStats(int now)
    {
        int elapsed = now - m_iBodyStatsStart;
        if (elapsed < BODY_STATS_MS)
            return;

        float seconds = elapsed / 1000.0;
        float frames = Math.Max(m_iBodyStatsFrames, 1);
        PS_FirstPersonDebugRows rows = new PS_FirstPersonDebugRows();
        rows.Add("Frames", string.Format("%1/s body, %2/s camera, %3 fps; longest gap %4 ms, %5 over %6 ms",
            Math.Round(m_iBodyStatsFrames / seconds), Math.Round((m_iFrameSeq - m_iStatsFrameSeq) / seconds), Math.Round(System.GetFPS()), m_iBodyStatsMaxGap, m_iBodyStatsLongGaps, 2 * BODY_PERIOD_MS));
        rows.Add("Size", string.Format("%1 words avg (max %2), %3 parts, %4 KB/s up",
            Math.Round(m_iBodyStatsWords / frames), m_iBodyStatsMaxWords, (m_iBodyStatsParts / frames).ToString(1, 2), Math.Round(m_iBodyStatsInts * 4 / 1024.0 / seconds)));
        rows.Add("Capture", string.Format("%1 ms a frame, of it send %2", (m_iBodyStatsCaptureMs / frames).ToString(1, 2), (m_iBodyStatsSendMs / frames).ToString(1, 2)));
        rows.Add("Recorder", m_BodyRecorder.TakeStats(m_iBodyStatsFrames));
        PS_FirstPersonLog.WriteRows(PS_FirstPersonLog.Sender(), string.Format("%1 s", Math.Round(seconds)), rows);
        m_iStatsFrameSeq = m_iFrameSeq;
        m_iBodyStatsCaptureMs = 0;
        m_iBodyStatsSendMs = 0;

        m_iBodyStatsStart = now;
        m_iBodyStatsFrames = 0;
        m_iBodyStatsWords = 0;
        m_iBodyStatsInts = 0;
        m_iBodyStatsMaxWords = 0;
        m_iBodyStatsParts = 0;
        m_iBodyStatsMaxGap = 0;
        m_iBodyStatsLongGaps = 0;
    }

    protected void SetBodySendState(bool isSending, string state)
    {
        m_bBodySending = isSending;
        if (state == m_sBodySendState)
            return;

        PS_FirstPersonLog.Write(PS_FirstPersonLog.Sender(), string.Format("body stream %1 (epoch %2)", state, m_BodyRecorder.GetEpoch()));
        m_sBodySendState = state;
    }

    /*
        Whether the body can show what this player sees, what the eye is tied to, and what the sight in
        use shows. Third person is left to the camera stream.

        sight: the entity owning the current sights - aiming or not, as long as a weapon with sights is in
        hand. The eye is streamed against it, and the watcher hangs its camera on the weapon carrying it,
        so the receiver, the optic and the eye all share one root and one set of errors. A turret's sights
        are in the body with the turret, see PS_FirstPersonSchema::GetScene.
    */
    protected bool GetBodyAnchor(ChimeraCharacter character, out IEntity sight, notnull PS_FirstPersonOptic optic)
    {
        sight = null;
        optic.Reset();

        if (!character)
            return false;

        TurretControllerComponent turretController = GetTurretController(character);

        CharacterControllerComponent characterController = character.GetCharacterController();
        if (!characterController || characterController.IsDead())
            return false;

        CameraHandlerComponent cameraHandler = GetCameraHandler(character);
        if (cameraHandler && cameraHandler.IsInThirdPerson())
            return false;

        // the binoculars are a gadget in the hand, and their picture is the 2D overlay
        if (!turretController && m_PlayerController && m_PlayerController.GetIsBinocularsZoomed())
        {
            SCR_2DOpticsComponent binoculars = GetBinocularOptics(character);
            if (binoculars)
            {
                sight = binoculars.GetOwner();
                CaptureBodyOverlay(binoculars, optic);
            }

            return true;
        }

        BaseSightsComponent sights = GetSightsFor(character, turretController);
        if (sights)
            sight = sights.GetOwner();

        if (!sights || !IsInSights(character, turretController))
            return true;

        // the picture in the sight, as each kind of optic describes it; none if it has nothing up this frame
        SCR_2DPIPSightsComponent pipSights = SCR_2DPIPSightsComponent.Cast(sights);
        if (pipSights && pipSights.PS_WriteOpticValues(character, optic.m_aValues))
        {
            optic.m_iKind = PS_FirstPersonOptic.PIP;
            optic.m_Sight = sights.GetOwner();
            return true;
        }

        SCR_2DOpticsComponent optics = SCR_2DOpticsComponent.Cast(sights);
        if (optics)
        {
            CaptureBodyOverlay(optics, optic);
            return true;
        }

        SCR_CollimatorSightsComponent collimator = SCR_CollimatorSightsComponent.Cast(sights);
        if (collimator && collimator.PS_WriteOpticValues(optic.m_aValues))
        {
            optic.m_iKind = PS_FirstPersonOptic.COLLIMATOR;
            optic.m_Sight = sights.GetOwner();
        }

        return true;
    }

    // a 2D sight or the binoculars: the picture is the display's layout, see PS_M_SCR_2DOpticsDisplay
    protected void CaptureBodyOverlay(notnull SCR_2DOpticsComponent optics, notnull PS_FirstPersonOptic optic)
    {
        if (!SCR_2DOpticsDisplay.PS_WriteOpticValues(optics, optic.m_aValues))
            return;

        optic.m_iKind = PS_FirstPersonOptic.OVERLAY;
        optic.m_Sight = optics.GetOwner();
    }

    protected void SendBodySchema(array<ref PS_FirstPersonSchemaPart> parts)
    {
        foreach (PS_FirstPersonSchemaPart part : parts)
        {
            if (Replication.IsServer())
                RPC_Server_BodySchema(part.m_iEpoch, part.m_iBaseEpoch, part.m_iIndex, part.m_iCount, part.m_aInts, part.m_aStrings);
            else
                Rpc(RPC_Server_BodySchema, part.m_iEpoch, part.m_iBaseEpoch, part.m_iIndex, part.m_iCount, part.m_aInts, part.m_aStrings);
        }
    }

    protected void SendBodyFrame(int epoch, array<int> packet)
    {
        array<ref array<int>> pieces = {};
        int packedInts = PS_FirstPersonWire.PackParts(packet, pieces);
        int parts = pieces.Count();
        if (parts < 1 || parts > PS_FirstPersonWire.MAX_PARTS)
            return;

        m_iBodySeq++;
        CountBodyFrame(packet.Count(), packedInts, parts);
        foreach (int part, array<int> data : pieces)
        {
            if (Replication.IsServer())
                RPC_Server_BodyFrame(epoch, m_iBodySeq, part, parts, data);
            else
                Rpc(RPC_Server_BodyFrame, epoch, m_iBodySeq, part, parts, data);
        }
    }

    /*
        Use player camera by default.
        If we're trying too spectate an admin doing something in GM/spectating someone - ignore his actual camera,
        use his own player camera instead. It stays around while something else owns the manager.
    */
    protected CameraBase GetStreamedCamera()
    {
        CameraManager cameraManager = GetGame().GetCameraManager();
        if (!cameraManager)
            return null;

        CameraBase camera = cameraManager.CurrentCamera();
        if (!camera)
            return null;

        // character cameras are the only PlayerCamera
        if (PlayerCamera.Cast(camera) || !PS_FirstPersonAccess.IsPrivilegedLocal())
            return camera;

        if (!m_PlayerController)
            return null;

        return m_PlayerController.GetPlayerCamera();
    }

    protected bool GetStreamedCameraTransform(out vector transform[4], out float fov)
    {
        CameraBase camera = GetStreamedCamera();
        if (!camera)
            return false;

        camera.GetWorldCameraTransform(transform);
        fov = camera.GetVerticalFOV();

        return true;
    }

    /*
        Both machines run this, which is why the choice is carried in the flags. While aiming the anchor is
        the hand bone, which CharacterCameraADS parents the player's camera to and the weapon hangs off, so
        the pose reproduces the matrix vanilla computed. The weapon entity itself would be a frame off.
    */
    static bool GetCameraAnchorTransform(ChimeraCharacter character, bool relativeToHand, out vector transform[4])
    {
        if (!character)
            return false;

        if (!relativeToHand)
        {
            character.GetWorldTransform(transform);
            return true;
        }

        if (!character.GetAnimation())
            return false;

        TNodeId boneIndex = character.GetAnimation().GetBoneIndex(HAND_PROP_BONE);
        if (boneIndex < 0)
            return false;

        vector boneTransform[4], characterTransform[4];
        character.GetAnimation().GetBoneMatrix(boneIndex, boneTransform);
        character.GetWorldTransform(characterTransform);
        Math3D.MatrixMultiply4(characterTransform, boneTransform, transform);

        return true;
    }

    static CameraHandlerComponent GetCameraHandler(ChimeraCharacter character)
    {
        if (!character)
            return null;

        return CameraHandlerComponent.Cast(character.FindComponent(CameraHandlerComponent));
    }

    /*
        Whether the hand bone is the frame the player's camera is really in. Only CharacterCameraADS parents
        itself there, and GetCurrentCamera() names the camera being blended to - so an ADS camera on its way
        out, which is what a reload starts, already reads false here.

        Reconstruction error scales with how far the anchor moves between capture and playback, and during a
        reload the hand travels the length of the animation while the character barely moves.
    */
    protected bool IsADSCameraLive(CameraHandlerComponent cameraHandler)
    {
        if (!cameraHandler || cameraHandler.IsCameraBlending())
            return false;

        return CharacterCameraADS.Cast(cameraHandler.GetCurrentCamera()) != null;
    }

    protected int BuildStateFlags(ChimeraCharacter character, TurretControllerComponent turretController, CameraHandlerComponent cameraHandler)
    {
        // the optic render path is a per client setting, and the watcher can only reproduce our sight
        // picture by taking ours rather than their own
        int flags = 0;
        if (SCR_Global.IsScope2DEnabled())
            flags |= PS_EFirstPersonStateFlags.SCOPE_2D;

        if (!character)
            return flags;

        BaseWeaponManagerComponent weaponManager = GetWeaponManagerFor(character, turretController);
        if (weaponManager)
        {
            if (IsInSights(character, turretController))
                flags |= PS_EFirstPersonStateFlags.ADS;

            // neither the selection nor the zoom step is replicated - vanilla sends only a zoom sound -
            // so a proxy keeps reporting whatever the weapon defaulted to and initialised with
            // in a turret the station's sights instead, see GetTurretSightsList
            if (turretController)
                flags = PackIndex(flags, GetTurretSightsIndex(turretController), SIGHTS_INDEX_SHIFT);
            else
                flags = PackIndex(flags, weaponManager.GetCurrentSightsIndex(), SIGHTS_INDEX_SHIFT);

            SCR_BaseVariableSightsFOVInfo zoomInfo = GetZoomInfo(GetSightsFor(character, turretController));
            if (zoomInfo)
                flags = PackIndex(flags, zoomInfo.GetCurrentIndex(), ZOOM_INDEX_SHIFT);
        }

        if (m_PlayerController && m_PlayerController.GetIsBinocularsZoomed())
            flags |= PS_EFirstPersonStateFlags.BINOCULARS;

        if (character.IsInVehicle())
            flags |= PS_EFirstPersonStateFlags.IN_VEHICLE;

        if (cameraHandler && cameraHandler.IsInThirdPerson())
            flags |= PS_EFirstPersonStateFlags.THIRD_PERSON;

        CharacterControllerComponent characterController = character.GetCharacterController();
        if (characterController && characterController.IsUnconscious())
            flags |= PS_EFirstPersonStateFlags.UNCONSCIOUS;

        // as SCR_DepthOfFieldEffect::GetDOFType decides it for the player, from state only the owner has
        if (characterController && characterController.IsWeaponRaised() && !characterController.IsGadgetInHands() && !characterController.GetInspect())
            flags |= PS_EFirstPersonStateFlags.NEAR_DOF;

        // the map is local UI state, so only the owner can report it; watchers mirror it over the stream
        SCR_MapEntity mapEntity = SCR_MapEntity.GetMapInstance();
        if (mapEntity && mapEntity.IsOpen())
            flags |= PS_EFirstPersonStateFlags.MAP_OPEN;

        return flags;
    }

    protected void StreamInfo()
    {
        string context = PS_FirstPersonContextProbe.GetActiveContextName();
        RplId characterId = SCR_EntityHelper.EntityToRplId(SCR_PlayerController.GetLocalControlledEntity());
        float focusFov = GetLocalFocusFov();

        // see PS_M_SCR_CollimatorSightsComponent
        float reticleScale = SCR_CollimatorSightsComponent.PS_GetLocalReticleScale();
        float opticBaseFov = GetLocalOpticBaseFov();

        if (context == m_sLastSentContext && characterId == m_LastSentCharId && focusFov == m_fLastSentFocusFov
            && reticleScale == m_fLastSentReticleScale && opticBaseFov == m_fLastSentOpticBaseFov)
            return;

        m_sLastSentContext = context;
        m_LastSentCharId = characterId;
        m_fLastSentFocusFov = focusFov;
        m_fLastSentReticleScale = reticleScale;
        m_fLastSentOpticBaseFov = opticBaseFov;

        if (Replication.IsServer())
            RPC_Server_Info(context, characterId, focusFov, reticleScale, opticBaseFov);
        else
            Rpc(RPC_Server_Info, context, characterId, focusFov, reticleScale, opticBaseFov);
    }

    /*
        The optic base FOV, which every widget of the sight picture divides by. It is resolved from the
        magnification exactly once, against whatever PlayerCamera::GetFocusFOV() read at that moment, and
        then cached for the lifetime of the component - so recomputing it from the current reference FOV
        lands somewhere else. On a modded vehicle sight that came out 4.5% low and widened the ocular.
    */
    protected float GetLocalOpticBaseFov()
    {
        ChimeraCharacter character = ChimeraCharacter.Cast(SCR_PlayerController.GetLocalControlledEntity());

        SCR_2DOpticsComponent optics;
        if (m_PlayerController && m_PlayerController.GetIsBinocularsZoomed())
            optics = GetBinocularOptics(character);
        else
            optics = SCR_2DOpticsComponent.Cast(GetActiveSights(character));

        if (!optics)
            return 0;

        return optics.GetFovZoomed();
    }

    /*
        Streamed because the watching machine cannot arrive at it: the PlayerCamera cast inside
        SCR_2DOpticsComponent::CalculateZoomFOV fails there - the spectator camera is not one - vanilla
        falls back to the full first person FOV, and a 4x optic flattens to roughly 1x.
    */
    protected float GetLocalFocusFov()
    {
        PlayerCamera playerCamera = PlayerCamera.Cast(GetStreamedCamera());
        if (playerCamera)
            return playerCamera.GetFocusFOV();

        CameraManager cameraManager = GetGame().GetCameraManager();
        if (!cameraManager)
            return 0;

        return cameraManager.GetFirstPersonFOV();
    }

    //------------------------------------------------------------------------------------------------
    // Server: relay to every watcher
    //------------------------------------------------------------------------------------------------
    [RplRpc(RplChannel.Unreliable, RplRcver.Server)]
    protected void RPC_Server_CameraFrame(vector position, vector angles, float fov, int flags, int seq)
    {
        // the operator switched it off: drop the watchers and let the sender stop capturing
        if (!IsEnabledByGameMode())
        {
            ServerDropAllWatchers();
            SetOwnerStreaming(false);
            return;
        }

        int ownerId = GetOwnerPlayerId();
        ServerDropDisallowedWatchers(ownerId);
        s_iCameraIn++;
        for (int i = m_aWatchers.Count() - 1; i >= 0; i--)
        {
            int watcherId = m_aWatchers[i];
            PS_FirstPersonSpectatorComponent watcherComp = FindByPlayerId(watcherId);
            if (!watcherComp)
            {
                // as in RPC_Server_BodyFrame
                ServerRemoveWatcher(watcherId);
                continue;
            }

            watcherComp.ServerForwardCameraFrame(ownerId, position, angles, fov, flags, seq);
            s_iCameraOut++;
        }

        ServerUpdateRelayStats();
    }

    // the server's share, for all senders together; from both relays, only one of them runs per sender
    protected static void ServerUpdateRelayStats()
    {
        int now = System.GetTickCount();
        int elapsed = now - s_iRelayStatsStart;
        if (elapsed < BODY_STATS_MS)
            return;

        // after nobody streamed for a while, start over rather than average the idle time in
        if (elapsed < 2 * BODY_STATS_MS)
        {
            float seconds = elapsed / 1000.0;
            float inKB = (s_iRelayedInInts * 4 + s_iCameraIn * CAMERA_FRAME_BYTES) / 1024.0 / seconds;
            float outKB = (s_iRelayedOutInts * 4 + s_iCameraOut * CAMERA_FRAME_BYTES) / 1024.0 / seconds;
            PS_FirstPersonDebugRows rows = new PS_FirstPersonDebugRows();
            rows.Add("Network", string.Format("in %1 KB/s, out %2 KB/s, total %3 KB/s (payload, body and camera)", Math.Round(inKB), Math.Round(outKB), Math.Round(inKB + outKB)));
            rows.Add("Parts", string.Format("body %1/s in, %2/s out; camera %3/s in, %4/s out",
                Math.Round(s_iRelayedIn / seconds), Math.Round(s_iRelayedOut / seconds), Math.Round(s_iCameraIn / seconds), Math.Round(s_iCameraOut / seconds)));
            rows.Add("Script", string.Format("body relay %1 ms/s", (s_iRelayMs / seconds).ToString(1, 1)));
            PS_FirstPersonLog.WriteRows("server", string.Format("relay %1 s, all senders", Math.Round(seconds)), rows);
        }

        s_iRelayStatsStart = now;
        s_iRelayedIn = 0;
        s_iRelayedOut = 0;
        s_iRelayedInInts = 0;
        s_iRelayedOutInts = 0;
        s_iCameraIn = 0;
        s_iCameraOut = 0;
        s_iRelayMs = 0;
    }

    /*
        Relayed part by part as it comes, and kept: once complete it is the schema a later watcher gets,
        see ServerAddWatcher. Reliable and in order, so a part out of place is the tail of one we never saw
        the head of.
    */
    [RplRpc(RplChannel.Reliable, RplRcver.Server)]
    protected void RPC_Server_BodySchema(int epoch, int baseEpoch, int index, int count, array<int> ints, array<string> strings)
    {
        PS_FirstPersonSchemaPart part = PS_FirstPersonSchemaPart.Make(epoch, baseEpoch, index, count, ints, strings);
        bool isComplete;
        if (m_aWatchers.IsEmpty() || !PS_FirstPersonSchemaPart.Collect(m_aIncomingSchemaParts, part, isComplete))
            return;

        int ownerId = GetOwnerPlayerId();
        ServerDropDisallowedWatchers(ownerId);
        foreach (int watcherId : m_aWatchers)
        {
            if (m_aWatchersAwaitingSchema.Contains(watcherId))
                continue;

            PS_FirstPersonSpectatorComponent watcherComp = FindByPlayerId(watcherId);
            if (watcherComp)
                watcherComp.ServerForwardBodySchema(ownerId, part);
        }

        if (!isComplete)
            return;

        // a full one replaces what is kept, a delta goes after it
        if (part.m_iBaseEpoch < 0)
            m_aSchemaParts = m_aIncomingSchemaParts;
        else if (!m_aSchemaParts.IsEmpty())
            SCR_ArrayHelperRefT<PS_FirstPersonSchemaPart>.InsertAll(m_aSchemaParts, m_aIncomingSchemaParts);

        m_aIncomingSchemaParts = new array<ref PS_FirstPersonSchemaPart>();

        foreach (int awaitingId : m_aWatchersAwaitingSchema)
        {
            ServerSendKeptSchema(awaitingId);
        }

        m_aWatchersAwaitingSchema.Clear();
    }

    [RplRpc(RplChannel.Unreliable, RplRcver.Server)]
    protected void RPC_Server_BodyFrame(int epoch, int seq, int part, int parts, array<int> data)
    {
        if (!IsEnabledByGameMode())
        {
            ServerDropAllWatchers();
            SetOwnerStreaming(false);
            return;
        }

        if (m_aWatchers.IsEmpty() || !data || data.Count() > PS_FirstPersonWire.PART_INTS || parts < 1 || parts > PS_FirstPersonWire.MAX_PARTS)
            return;

        int start = System.GetTickCount();
        int ownerId = GetOwnerPlayerId();
        ServerDropDisallowedWatchers(ownerId);
        int ints = data.Count();
        for (int i = m_aWatchers.Count() - 1; i >= 0; i--)
        {
            int watcherId = m_aWatchers[i];
            PS_FirstPersonSpectatorComponent watcherComp = FindByPlayerId(watcherId);
            if (!watcherComp)
            {
                // disconnected, see OnDelete: otherwise the owner streams on to nobody
                ServerRemoveWatcher(watcherId);
                continue;
            }

            watcherComp.ServerForwardBodyFrame(ownerId, epoch, seq, part, parts, data);
            s_iRelayedOut++;
            s_iRelayedOutInts += ints;
        }

        s_iRelayedIn++;
        s_iRelayedInInts += ints;
        s_iRelayMs += System.GetTickCount() - start;
        ServerUpdateRelayStats();
    }

    [RplRpc(RplChannel.Reliable, RplRcver.Server)]
    protected void RPC_Server_Info(string context, RplId characterId, float focusFov, float reticleScale, float opticBaseFov)
    {
        if (CanSpectate(GetOwnerPlayerId()))
        {
            ServerDropAllWatchers();
            SetOwnerStreaming(false);
            return;
        }

        int ownerId = GetOwnerPlayerId();
        ServerDropDisallowedWatchers(ownerId);
        foreach (int watcherId : m_aWatchers)
        {
            PS_FirstPersonSpectatorComponent watcherComp = FindByPlayerId(watcherId);
            if (watcherComp)
                watcherComp.ServerForwardInfo(ownerId, context, characterId, focusFov, reticleScale, opticBaseFov);
        }
    }

    //------------------------------------------------------------------------------------------------
    // Watcher: feed the view
    //------------------------------------------------------------------------------------------------
    [RplRpc(RplChannel.Reliable, RplRcver.Owner)]
    protected void RPC_Owner_SpectateStarted(int targetPlayerId, string targetName, vector targetPosition)
    {
        PS_FirstPersonSpectatorView.GetInstance().Start(targetPlayerId, targetName, targetPosition);
    }

    [RplRpc(RplChannel.Reliable, RplRcver.Owner)]
    protected void RPC_Owner_SpectateStopped()
    {
        PS_FirstPersonSpectatorView.GetInstance().Stop();
    }

    [RplRpc(RplChannel.Unreliable, RplRcver.Owner)]
    protected void RPC_Owner_CameraFrame(int fromPlayerId, vector position, vector angles, float fov, int flags, int seq)
    {
        PS_FirstPersonSpectatorView.GetInstance().OnCameraFrame(fromPlayerId, position, angles, fov, flags, seq);
    }

    [RplRpc(RplChannel.Reliable, RplRcver.Owner)]
    protected void RPC_Owner_Info(int fromPlayerId, string context, RplId characterId, float focusFov, float reticleScale, float opticBaseFov)
    {
        PS_FirstPersonSpectatorView.GetInstance().OnInfo(fromPlayerId, context, characterId, focusFov, reticleScale, opticBaseFov);
    }

    [RplRpc(RplChannel.Reliable, RplRcver.Owner)]
    protected void RPC_Owner_BodySchema(int fromPlayerId, int epoch, int baseEpoch, int index, int count, array<int> ints, array<string> strings)
    {
        PS_FirstPersonSpectatorView.GetInstance().OnBodySchema(fromPlayerId, PS_FirstPersonSchemaPart.Make(epoch, baseEpoch, index, count, ints, strings));
    }

    [RplRpc(RplChannel.Unreliable, RplRcver.Owner)]
    protected void RPC_Owner_BodyFrame(int fromPlayerId, int epoch, int seq, int part, int parts, array<int> data)
    {
        PS_FirstPersonSpectatorView.GetInstance().OnBodyFrame(fromPlayerId, epoch, seq, part, parts, data);
    }

    [RplRpc(RplChannel.Reliable, RplRcver.Owner)]
    protected void RPC_Owner_Notification(string message)
    {
        ShowLocalMessage(message);
    }

    protected void ShowLocalMessage(string message)
    {
        PlayerController pc = GetGame().GetPlayerController();
        if (!pc)
            return;

        SCR_ChatComponent chatComp = SCR_ChatComponent.Cast(pc.FindComponent(SCR_ChatComponent));
        if (chatComp)
            chatComp.ShowMessage(message);
    }
}
