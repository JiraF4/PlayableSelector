class PS_AlivePlayerSelector : SCR_ButtonBaseComponent
{
	// Const
	protected const ResourceName m_sImageSet = "{D17288006833490F}UI/Textures/Icons/icons_wrapperUI-32.imageset";
	protected ref Color m_DeathColor = Color.FromInt(0xFF2c2c2c);
	
	// Cache global
	protected PS_PlayableManager m_PlayableManager;
	protected PlayerController m_PlayerController;
	protected SCR_FactionManager m_FactionManager;
	
	// Parameters
	protected PS_AlivePlayerGroup m_AliveGroup;
	protected PS_SpectatorMenu m_mSpectatorMenu;
	protected RplId m_iPlayableId;
	
	// Cache parameters
	protected PS_AlivePlayerList m_AlivePlayerList;
	protected PS_PlayableContainer m_PlayableContainer;
	protected SCR_CharacterDamageManagerComponent m_CharacterDamageManagerComponent;
	protected bool m_bDead;
	
	// Widgets
	protected ImageWidget m_wPlayerFactionColor;
	protected ImageWidget m_wUnitIcon;
	protected ImageWidget m_wDeadIcon;
	protected RichTextWidget m_wPlayerName;
	
	// Init
	override void HandlerAttached(Widget w)
	{
		super.HandlerAttached(w);
		
		// Widgets
		m_wUnitIcon = ImageWidget.Cast(w.FindAnyWidget("UnitIcon"));
		m_wDeadIcon = ImageWidget.Cast(w.FindAnyWidget("DeadIcon"));
		m_wPlayerName = RichTextWidget.Cast(w.FindAnyWidget("PlayerName"));
		m_wPlayerFactionColor = ImageWidget.Cast(w.FindAnyWidget("PlayerFactionColor"));
		
		// Cache global
		m_PlayableManager = PS_PlayableManager.GetInstance();
		m_PlayerController = GetGame().GetPlayerController();
		m_FactionManager = SCR_FactionManager.Cast(GetGame().GetFactionManager());
		
		GetGame().GetCallqueue().CallLater(AddOnClick, 0);
	}

	override void HandlerDeattached(Widget w)
	{
		UnsubscribeEvents();
		super.HandlerDeattached(w);
	}

	protected void UnsubscribeEvents()
	{
		if (GetGame() && GetGame().GetCallqueue())
			GetGame().GetCallqueue().Remove(AddOnClick);
		if (m_OnClicked)
			m_OnClicked.Remove(AlivePlayerButtonClicked);
		if (m_PlayableContainer)
		{
			m_PlayableContainer.GetOnPlayerChange().Remove(UpdatePlayerWrap);
			m_PlayableContainer.GetOnDamageStateChanged().Remove(UpdateDammage);
			m_PlayableContainer.GetOnUnregister().Remove(RemoveSelf);
		}
		if (m_AlivePlayerList)
			m_AlivePlayerList.GetOnShowDead().Remove(UpdateShowDead);
	}
	
	void AddOnClick()
	{
		m_OnClicked.Insert(AlivePlayerButtonClicked);
	}
	
	// Set parameters
	void SetPlayable(int playableId)
	{
		m_iPlayableId = playableId;
		
		// Cache parameters
		m_PlayableContainer = m_PlayableManager.GetPlayableById(playableId);
		
		// Temp
		Faction faction = m_PlayableContainer.GetFaction();
		
		// Initial setup
		m_wPlayerFactionColor.SetColor(faction.GetFactionColor());
		EDamageState damageState = m_PlayableContainer.GetDamageState();
		UpdateDammage(damageState);
		UpdatePlayer(m_PlayableManager.GetPlayerByPlayableRemembered(m_iPlayableId));
		UpdateShowDead(m_AlivePlayerList.IsShowDead());
		
		// Events
		m_PlayableContainer.GetOnPlayerChange().Insert(UpdatePlayerWrap);
		m_PlayableContainer.GetOnDamageStateChanged().Insert(UpdateDammage);
		m_PlayableContainer.GetOnUnregister().Insert(RemoveSelf);
	}
	
	void SetSpectatorMenu(PS_SpectatorMenu spectatorMenu)
	{
		m_mSpectatorMenu = spectatorMenu;
	}
	
	void SetAlivePlayerList(PS_AlivePlayerList alivePlayerList)
	{
		m_AlivePlayerList = alivePlayerList;
		m_AlivePlayerList.GetOnShowDead().Insert(UpdateShowDead);
	}
	
	void SetAliveGroup(PS_AlivePlayerGroup alivePlayerGroup)
	{
		m_AliveGroup = alivePlayerGroup;
	}
	
	// Updates
	void UpdateDammage(EDamageState state)
	{
		m_bDead = state == EDamageState.DESTROYED;
		if (m_bDead)
		{
			m_wRoot.SetVisible(m_AlivePlayerList.IsShowDead());
			m_AlivePlayerList.OnAliveDie(m_PlayableContainer);
			m_wUnitIcon.SetVisible(false);
			m_wDeadIcon.SetVisible(true);
			//m_wUnitIcon.LoadImageFromSet(0, m_sImageSet, "death");
			m_wDeadIcon.SetColor(m_DeathColor);
			m_wPlayerName.SetColor(m_DeathColor);
		}
		else
		{
			// Respawn / revive: restore the alive look (the old code left the dead icon visible) and
			// re-tally, since the faction alive-count was never restored when a unit came back.
			m_PlayableContainer.SetIconTo(m_wUnitIcon);
			m_wUnitIcon.SetVisible(true);
			m_wDeadIcon.SetVisible(false);
			m_wPlayerName.SetColor(Color.White);
			UpdateShowDead(m_AlivePlayerList.IsShowDead());
			m_AlivePlayerList.RecomputeFactionCounts();
		}
	}
	
	void UpdatePlayerWrap(int oldPlayerId, int playerId)
	{
		UpdatePlayer(m_PlayableManager.GetPlayerByPlayableRemembered(m_PlayableContainer.GetRplId()))
	}
	void UpdatePlayer(int playerId)
	{
		// GetPlayerName now prefers the live engine name, so a late-joiner/reconnect slotted by the Game
		// Master resolves to the nickname here (was the role name when the name cache hadn't filled yet).
		//
		// Fallback: if the RplId was never registered (e.g. clone-and-teleport from unstuck mod),
		// try the LIVE mapping, then resolve from the entity's network owner.
		if (playerId <= 0)
			playerId = m_PlayableManager.GetPlayerByPlayable(m_PlayableContainer.GetRplId());
		if (playerId <= 0)
		{
			PS_PlayableComponent pc = m_PlayableContainer.GetPlayableComponent();
			if (pc && pc.GetOwner())
				playerId = GetGame().GetPlayerManager().GetPlayerIdFromControlledEntity(pc.GetOwner());
		}
		string playerName = m_PlayableManager.GetPlayerName(playerId);
		if (playerName == "") // No player
			playerName = m_PlayableContainer.GetName();
		m_wPlayerName.SetText(playerName);
	}
	
	void RemoveSelf()
	{
		UnsubscribeEvents();
		m_wRoot.RemoveFromHierarchy();
		m_AliveGroup.OnAliveRemoved(m_PlayableContainer);
		m_AlivePlayerList.OnAliveRemoved(m_PlayableContainer);
	}
	
	void UpdateShowDead(bool showDead)
	{
		m_wRoot.SetVisible(showDead || !m_bDead);
	}
	
	// --------------------------------------------------------------------------------------------------------------------------------
	// Buttons
	override bool OnClick(Widget w, int x, int y, int button)
	{
		super.OnClick(w, x, y, button);
		if (button == 1)
		{
			RplComponent rplComponent = RplComponent.Cast(Replication.FindItem(m_iPlayableId));
			if (rplComponent)
			{
				SCR_ChimeraCharacter character = SCR_ChimeraCharacter.Cast(rplComponent.GetEntity());
				OpenContext(character);
			}
			return false;
		}
		if (button != 0)
			return false;
		
		AlivePlayerButtonClicked(this);
		return false;
	}
	// --------------------------------------------------------------------------------------------------------------------------------
	void OpenContext(SCR_ChimeraCharacter character)
	{
		PS_SpectatorMenu spectatorMenu = PS_SpectatorMenu.Cast(GetGame().GetMenuManager().GetTopMenu());

		MenuBase menu = GetGame().GetMenuManager().GetTopMenu();
		if (!menu)
			return;

		PS_PlayableComponent playableComponent = character.PS_GetPlayable();
		if (!playableComponent)
			return;

		int playerId = PS_PlayableManager.GetInstance().GetPlayerByPlayable(playableComponent.GetRplId());

		// Locked first-person spectators may only switch the watched teammate, hiding the other side.
		bool locked = spectatorMenu && spectatorMenu.IsFirstPersonSpectatorLocked_C();
		if (locked && (playerId < 1 || spectatorMenu.IsLockedSpectatorEnemyFaction(playableComponent.GetFactionKey()) || spectatorMenu.IsFirstPersonViewTargetCurrent(playerId)))
			return;

		string playerName = PS_PlayableManager.GetInstance().GetPlayerName(playerId);
		if (playerName == "")
		{
			playerName = playableComponent.GetName();
		}
		PS_ContextMenu contextMenu = PS_ContextMenu.CreateContextMenuOnMousePosition(menu.GetRootWidget(), playerName);

		if (locked)
		{
			contextMenu.ActionFirstPersonView(character).Insert(OnActionFirstPersonView);
			return;
		}

		PS_AttachManualCameraObserverComponent attachComponent = PS_AttachManualCameraObserverComponent.s_Instance;
		if (!attachComponent.GetTarget())
			contextMenu.ActionAttachTo(character).Insert(OnActionAttachTo);
		else
			contextMenu.ActionDetachFrom(character).Insert(OnActionDetachFrom);
		contextMenu.ActionLookAt(character).Insert(OnActionLookAt);
		contextMenu.ActionFirstPersonView(character).Insert(OnActionFirstPersonView);
		contextMenu.ActionRespawnInPlace(playableComponent.GetRplId(), playerId);
		if (playerId > 0)
		{
			contextMenu.ActionDirectMessage(playerId);
			contextMenu.ActionKick(playerId);
			
			if (PS_PlayersHelper.IsAdminOrServer())
			{
				contextMenu.ActionGetArmaId(playerId);
			}
		}
	}
	void OnActionAttachTo(PS_ContextAction contextAction, PS_ContextActionDataCharacter contextActionDataCharacter)
	{
		PS_AttachManualCameraObserverComponent attachComponent = PS_AttachManualCameraObserverComponent.s_Instance;
		if (!attachComponent)
			return;
		
		SCR_ChimeraCharacter character = contextActionDataCharacter.GetCharacter();
		attachComponent.AttachTo(character);
	}
	void OnActionDetachFrom(PS_ContextAction contextAction, PS_ContextActionDataCharacter contextActionDataCharacter)
	{
		PS_AttachManualCameraObserverComponent attachComponent = PS_AttachManualCameraObserverComponent.s_Instance;
		if (!attachComponent)
			return;
		
		attachComponent.Detach();
	}
	void OnActionLookAt(PS_ContextAction contextAction, PS_ContextActionDataCharacter contextActionDataCharacter)
	{
		SCR_ChimeraCharacter character = contextActionDataCharacter.GetCharacter();
		PS_SpectatorLabel spectatorLabel = PS_SpectatorLabel.Cast(character.FindComponent(PS_SpectatorLabel));
		if (!spectatorLabel)
			return;
		PS_SpectatorMenu spectatorMenu = PS_SpectatorMenu.Cast(GetGame().GetMenuManager().GetTopMenu());
		if (!spectatorMenu)
			return;
		spectatorMenu.SetLookTarget(spectatorLabel.GetLabelIcon());
	}
	void OnActionFirstPersonView(PS_ContextAction contextAction, PS_ContextActionDataCharacter contextActionDataCharacter)
	{
		PS_AttachManualCameraObserverComponent attachComponent = PS_AttachManualCameraObserverComponent.s_Instance;
		if (!attachComponent)
			return;
		
		PS_SpectatorMenu spectatorMenu = PS_SpectatorMenu.Cast(GetGame().GetMenuManager().GetTopMenu());
		if (!spectatorMenu)
			return;
		
		spectatorMenu.SetLookTarget(null);
		attachComponent.Detach();
		
		// the head lock only looked like their view; the stream is it
		// Enforced like SetCameraCharacter, so the server applies the faction lock to this switch too.
		SCR_ChimeraCharacter character = contextActionDataCharacter.GetCharacter();
		spectatorMenu.RequestFirstPersonView(character, true);
	}
	
	// -------------------- Buttons events --------------------
	void AlivePlayerButtonClicked(SCR_ButtonBaseComponent playerButton)
	{
		if (!m_mSpectatorMenu || !m_PlayableContainer)
			return;

		if (m_mSpectatorMenu.IsFirstPersonSpectatorLocked_C())
		{
			// Locked first-person spectators may switch to a living teammate, but not across the faction lock.
			if (m_mSpectatorMenu.IsLockedSpectatorEnemyFaction(m_PlayableContainer.GetFactionKey()))
				return;

			m_mSpectatorMenu.SetCameraCharacter(m_PlayableContainer.GetRplId());
			return;
		}

		if (m_mSpectatorMenu.IsSpectatorEnemyFactionBlocked_C(m_PlayableContainer.GetFactionKey()))
			return;

		m_mSpectatorMenu.FlyCameraToPlayable_C(m_PlayableContainer.GetRplId());
	}
	
}
