// Widget displays info about faction witch contains any playable character.
// Path: {DA22ED7112FA8028}UI/Lobby/FactionSelector.layout
// Part of Lobby menu PS_CoopLobby ({9DECCA625D345B35}UI/Lobby/CoopLobby.layout)


class PS_FactionSelector : SCR_ButtonBaseComponent
{
	// Cache global
	protected PS_GameModeCoop m_GameModeCoop;
	protected PS_PlayableManager m_PlayableManager;
	protected PlayerController m_PlayerController;
	protected int m_iCurrentPlayerId;
	
	// Vars
	protected int m_iCount;
	protected int m_iMaxCount;
	protected int m_iLockedCount;
	protected SCR_Faction m_faction;
	protected PS_CoopLobby m_CoopLobby;
	
	// Widgets
	protected ImageWidget m_wFactionFlag;
	protected TextWidget m_wFactionName;
	protected ImageWidget m_wFactionColor;
	protected TextWidget m_wFactionCounter;
	protected ImageWidget m_wLockImage;
	protected Widget m_wOverlay;
	protected Widget m_wDefenseBadge;
	protected Widget m_wAttackBadge;
	
	override void HandlerAttached(Widget w)
	{
		super.HandlerAttached(w);
		
		// Cache global
		m_GameModeCoop = PS_GameModeCoop.Cast(GetGame().GetGameMode());
		m_PlayableManager = PS_PlayableManager.GetInstance();
		m_PlayerController = GetGame().GetPlayerController();
		if (m_PlayerController)
			m_iCurrentPlayerId = m_PlayerController.GetPlayerId();
		
		// Widgets
		m_wFactionFlag = ImageWidget.Cast(w.FindAnyWidget("FactionFlag"));
		m_wFactionName = TextWidget.Cast(w.FindAnyWidget("FactionName"));
		m_wFactionColor = ImageWidget.Cast(w.FindAnyWidget("FactionColor"));
		m_wFactionCounter = TextWidget.Cast(w.FindAnyWidget("FactionCounter"));
		m_wLockImage = ImageWidget.Cast(w.FindAnyWidget("LockImage"));
		m_wOverlay = w.FindAnyWidget("Overlay");
		m_wDefenseBadge = w.FindAnyWidget("DefenseBadge");
		m_wAttackBadge = w.FindAnyWidget("AttackBadge");
		if (GetGame().InPlayMode())
		{
			if (m_wDefenseBadge)
				m_wDefenseBadge.SetVisible(false);
			if (m_wAttackBadge)
				m_wAttackBadge.SetVisible(false);
		}
		
		// Buttons
		m_OnClicked.Insert(OnClicked);
		UpdateVisualSelection();
	}
	
	void SetFaction(SCR_Faction faction)
	{
		m_faction = faction;
		
		UIInfo uiInfo = faction.GetUIInfo();
		
		m_wFactionName.SetText(m_faction.GetFactionName());
		m_wFactionColor.SetColor(m_faction.GetOutlineFactionColor());
		m_wFactionFlag.LoadImageTexture(0, uiInfo.GetIconPath());
		UpdateBadges();
	}

	void UpdateBadges()
	{
		if (!m_faction)
		{
			if (m_wDefenseBadge)
				m_wDefenseBadge.SetVisible(false);
			if (m_wAttackBadge)
				m_wAttackBadge.SetVisible(false);
			return;
		}

		FactionKey factionKey = m_faction.GetFactionKey();
		PS_DefenseRotationManager manager = PS_DefenseRotationManager.GetInstance();
		bool isDefense = manager && manager.IsDefenseFaction(factionKey);
		bool isAttack = manager && manager.IsAttackFaction(factionKey);

		if (m_wDefenseBadge)
			m_wDefenseBadge.SetVisible(isDefense);
		if (m_wAttackBadge)
			m_wAttackBadge.SetVisible(isAttack);
	}
	
	void SetCount(int count)
	{
		m_iCount = count;
		UpdateCounter();
	}
	
	void SetMaxCount(int maxCount)
	{
		m_iMaxCount = maxCount;
		
		UpdateCounter();
	}
	
	void SetLockedCount(int lockedCount)
	{
		m_iLockedCount = lockedCount;
		
		UpdateCounter();
	}
	
	void SetCoopLobby(PS_CoopLobby coopLobby)
	{
		m_CoopLobby = coopLobby;
	}
	
	int GetCount()
	{
		return m_iCount;
	}
	
	int GetMaxCount()
	{
		return m_iMaxCount;
	}
	
	int GetLockedCount()
	{
		return m_iLockedCount;
	}
	
	void UpdateCounter()
	{
		if (m_iMaxCount - m_iLockedCount == 0)
		{
			m_wFactionCounter.SetText("#PS_Lobby_Locked");
			return;
		}
		m_wFactionCounter.SetText(m_iCount.ToString() + " / " + (m_iMaxCount - m_iLockedCount).ToString());
	}
	
	Faction GetFaction()
	{
		return m_faction;
	}

	override void SetToggled(bool toggled, bool animate = true, bool invokeChange = true, bool instant = false)
	{
		super.SetToggled(toggled, animate, invokeChange, instant);
		UpdateVisualSelection();
	}

	override bool OnMouseLeave(Widget w, Widget enterW, int x, int y)
	{
		bool res = super.OnMouseLeave(w, enterW, x, y);
		if (m_bIsToggled)
			ShowBorder(true, false);
		return res;
	}

	override bool OnFocusLost(Widget w, int x, int y)
	{
		bool res = super.OnFocusLost(w, x, y);
		if (m_bIsToggled)
			ShowBorder(true, false);
		return res;
	}

	protected void UpdateVisualSelection()
	{
		if (m_wOverlay)
		{
			if (m_bIsToggled)
				m_wOverlay.SetOpacity(1.0);
			else
				m_wOverlay.SetOpacity(0.45);
		}
		ShowBorder(m_bIsToggled, false);
	}
	
	// --------------------------------------------------------------------------------------------------------------------------------
	// Buttons
	override bool OnClick(Widget w, int x, int y, int button)
	{
		if (button == 1)
		{
			OpenContext();
			return false;
		}

		return super.OnClick(w, x, y, button);
	}

	void OpenContext()
	{
		if (!PS_PlayersHelper.IsAdminOrServer() || !m_faction || !m_CoopLobby)
			return;

		PS_DefenseRotationManager manager = PS_DefenseRotationManager.GetInstance();
		if (!manager)
			return;

		FactionKey factionKey = m_faction.GetFactionKey();
		if (factionKey == "")
			return;

		bool isDefense = manager.IsManualDefenseFaction(factionKey);
		bool canMarkDefense = !isDefense && manager.CanSetManualDefenseFaction(factionKey, true);
		bool hasManual = manager.HasManualDefenseFactions();
		if (!isDefense && !canMarkDefense && !hasManual)
			return;

		PS_ContextMenu contextMenu = PS_ContextMenu.CreateContextMenuOnMousePosition(m_CoopLobby.GetRootWidget(), m_faction.GetFactionName());
		if (!contextMenu)
			return;

		if (isDefense)
			contextMenu.ActionClearDefenseFaction(factionKey);
		else if (canMarkDefense)
			contextMenu.ActionSetDefenseFaction(factionKey);

		if (hasManual)
			contextMenu.ActionResetManualDefense();
	}

	void OnClicked()
	{
		m_CoopLobby.SwitchCurrentFaction(m_faction);
		
		SCR_EGameModeState gameState = m_GameModeCoop.GetState();
		if (gameState == SCR_EGameModeState.SLOTSELECTION)
			m_CoopLobby.SwitchVoiceChatFaction(m_faction.GetFactionKey());
	}
}