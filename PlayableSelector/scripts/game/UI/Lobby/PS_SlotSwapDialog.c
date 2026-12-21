//! @brief Confirmation dialog for incoming slot swap and squad leader transfer offers.
//! @note Mounted over the active lobby or briefing menu via SCR_ConfigurableDialogUi;
//!       content layout SlotSwapDialogContent.layout provides IgnoreSenderButton and IgnoreSenderCheckMark.
class PS_SlotSwapDialog : SCR_ConfigurableDialogUi
{
	static const ResourceName DIALOGS_CONFIG = "{E579CDA6D139CA2D}Configs/Dialogs/PS_SlotSwapDialogs.conf";
	static const string PRESET_TAG = "PS_SlotSwapConfirm";

	protected static PS_SlotSwapDialog s_ActiveDialog;

	protected int m_iRequestId;
	protected int m_iSenderPlayerId;
	protected RplId m_iSenderPlayableId;
	protected RplId m_iTargetPlayableId;
	protected bool m_bIsLeaderTransfer;
	protected int m_iRemainingSec;
	protected bool m_bResponded;

	protected bool m_bCrossFaction;
	protected string m_sSenderName;
	protected string m_sSlotName;
	protected string m_sGroupName;
	protected string m_sOppositeFactionName;

	protected SCR_ButtonBaseComponent m_IgnoreButton;
	protected ImageWidget m_wIgnoreCheckMark;
	protected ImageWidget m_wIgnoreOutline;

	//------------------------------------------------------------------------------------------------
	void PS_SlotSwapDialog(int requestId, int senderPlayerId, RplId senderPlayableId, RplId targetPlayableId, bool isLeaderTransfer, int timeoutSec)
	{
		m_iRequestId = requestId;
		m_iSenderPlayerId = senderPlayerId;
		m_iSenderPlayableId = senderPlayableId;
		m_iTargetPlayableId = targetPlayableId;
		m_bIsLeaderTransfer = isLeaderTransfer;
		m_iRemainingSec = timeoutSec;
		if (m_iRemainingSec < 1)
			m_iRemainingSec = 1;
	}

	//------------------------------------------------------------------------------------------------
	static void OpenOffer(int requestId, int senderPlayerId, RplId senderPlayableId, RplId targetPlayableId, bool isLeaderTransfer, int timeoutSec)
	{
		if (s_ActiveDialog)
		{
			s_ActiveDialog.m_bResponded = true;
			s_ActiveDialog.Close();
			s_ActiveDialog = null;
		}

		PS_SlotSwapDialog dialog = new PS_SlotSwapDialog(requestId, senderPlayerId, senderPlayableId, targetPlayableId, isLeaderTransfer, timeoutSec);
		SCR_ConfigurableDialogUi created = SCR_ConfigurableDialogUi.CreateFromPreset(DIALOGS_CONFIG, PRESET_TAG, dialog);
		if (!created)
			Print(string.Format("[PS_SlotSwapDialog] CreateFromPreset failed for requestId=%1, sender=%2", requestId, senderPlayerId), LogLevel.ERROR);
	}

	//------------------------------------------------------------------------------------------------
	static void ForceCloseOffer(int requestId)
	{
		if (!s_ActiveDialog)
			return;
		if (requestId > 0 && s_ActiveDialog.m_iRequestId != requestId)
			return;

		s_ActiveDialog.m_bResponded = true;
		s_ActiveDialog.Close();
	}

	//------------------------------------------------------------------------------------------------
	override void OnMenuOpen(SCR_ConfigurableDialogUiPreset preset)
	{
		super.OnMenuOpen(preset);
		s_ActiveDialog = this;

		// CoopLobby.layout root uses Z Order 9, which otherwise renders on top of ConfigurableDialogProxy (Z Order 0).
		if (m_ProxyMenu && m_ProxyMenu.GetRootWidget())
			m_ProxyMenu.GetRootWidget().SetZOrder(100);

		if (m_bIsLeaderTransfer)
			SetTitle("#PS-Lobby_TransferLeaderTitle");
		else
			SetTitle("#PS-Lobby_SlotSwapTitle");

		ResolveOfferDetails();
		InitIgnoreCheckbox();
		RefreshMessage();

		ScriptCallQueue callQueue = GetGame().GetCallqueue();
		if (callQueue)
			callQueue.CallLater(UpdateCountdown, 1000, true);
	}

	//------------------------------------------------------------------------------------------------
	protected void ResolveOfferDetails()
	{
		m_sSenderName = "";
		m_sSlotName = "";
		m_sGroupName = "";
		m_sOppositeFactionName = "";
		m_bCrossFaction = false;

		PS_PlayableManager playableManager = PS_PlayableManager.GetInstance();
		if (!playableManager)
			return;

		m_sSenderName = PS_PlayersHelper.StripMarkup(playableManager.GetPlayerName(m_iSenderPlayerId));

		PS_PlayableContainer senderPlayable = playableManager.GetPlayableById(m_iSenderPlayableId);
		PS_PlayableContainer targetPlayable = playableManager.GetPlayableById(m_iTargetPlayableId);

		if (senderPlayable)
		{
			string rawSlotName = senderPlayable.GetName();
			if (rawSlotName != "")
				m_sSlotName = WidgetManager.Translate(rawSlotName);
		}
		if (m_sSlotName == "")
		{
			string roleName = playableManager.GetPlayableRoleName(m_iSenderPlayableId);
			if (roleName != "")
				m_sSlotName = WidgetManager.Translate(roleName);
		}

		SCR_AIGroup senderGroup = playableManager.GetPlayerGroupByPlayable(m_iSenderPlayableId);
		if (senderGroup)
			m_sGroupName = PS_GroupHelper.GetGroupFullName(senderGroup);

		FactionKey senderFactionKey = "";
		FactionKey targetFactionKey = "";
		if (senderPlayable)
			senderFactionKey = senderPlayable.GetFactionKey();
		if (targetPlayable)
			targetFactionKey = targetPlayable.GetFactionKey();

		m_bCrossFaction = senderFactionKey != "" && targetFactionKey != "" && senderFactionKey != targetFactionKey;
		if (m_bCrossFaction && senderPlayable)
		{
			SCR_Faction senderFaction = senderPlayable.GetFaction();
			if (senderFaction && senderFaction.GetFactionName() != "")
				m_sOppositeFactionName = WidgetManager.Translate(senderFaction.GetFactionName());
			else
				m_sOppositeFactionName = senderFactionKey;
		}
	}

	//------------------------------------------------------------------------------------------------
	protected void InitIgnoreCheckbox()
	{
		Widget contentRoot = GetContentLayoutRoot();
		if (!contentRoot)
			return;

		Widget buttonWidget = contentRoot.FindAnyWidget("IgnoreSenderButton");
		if (buttonWidget)
			m_IgnoreButton = SCR_ButtonBaseComponent.Cast(buttonWidget.FindHandler(SCR_ButtonBaseComponent));

		m_wIgnoreCheckMark = ImageWidget.Cast(contentRoot.FindAnyWidget("IgnoreSenderCheckMark"));
		if (m_wIgnoreCheckMark)
			m_wIgnoreCheckMark.SetVisible(false);

		m_wIgnoreOutline = ImageWidget.Cast(contentRoot.FindAnyWidget("CheckBoxOutline"));
		if (m_wIgnoreOutline)
			m_wIgnoreOutline.SetColor(Color.FromRGBA(115, 115, 115, 230));

		if (m_IgnoreButton)
		{
			m_IgnoreButton.SetToggled(false, false);
			m_IgnoreButton.m_OnToggled.Insert(OnIgnoreToggled);
		}
	}

	//------------------------------------------------------------------------------------------------
	protected void OnIgnoreToggled(SCR_ButtonBaseComponent button, bool toggled)
	{
		if (m_wIgnoreCheckMark)
			m_wIgnoreCheckMark.SetVisible(toggled);
		if (m_wIgnoreOutline)
		{
			if (toggled)
				m_wIgnoreOutline.SetColor(Color.FromRGBA(227, 125, 23, 255));
			else
				m_wIgnoreOutline.SetColor(Color.FromRGBA(115, 115, 115, 230));
		}
	}

	//------------------------------------------------------------------------------------------------
	protected void RefreshMessage()
	{
		string header;
		if (m_bIsLeaderTransfer)
			header = WidgetManager.Translate("#PS-Lobby_TransferLeaderHeader", m_sSenderName);
		else
			header = WidgetManager.Translate("#PS-Lobby_SlotSwapOfferHeader", m_sSenderName);

		string details = "";
		if (m_sSlotName != "")
			details = WidgetManager.Translate("#PS-Lobby_SlotSwapFieldSlot", m_sSlotName);
		if (m_sGroupName != "")
		{
			if (details != "")
				details = details + "\n";
			details = details + WidgetManager.Translate("#PS-Lobby_SlotSwapFieldSquad", m_sGroupName);
		}
		if (m_bCrossFaction && m_sOppositeFactionName != "")
		{
			if (details != "")
				details = details + "\n";
			details = details + WidgetManager.Translate("#PS-Lobby_SlotSwapFieldFaction", m_sOppositeFactionName);
		}

		string msg = header;
		if (details != "")
			msg = msg + "\n\n" + details;
		msg = msg + "\n\n" + WidgetManager.Translate("#PS-Lobby_SlotSwapTimeLeft", m_iRemainingSec.ToString());

		SetMessage(msg);
	}

	//------------------------------------------------------------------------------------------------
	protected void UpdateCountdown()
	{
		m_iRemainingSec--;
		if (m_iRemainingSec < 0)
			m_iRemainingSec = 0;

		RefreshMessage();

		if (m_iRemainingSec <= 0)
		{
			ScriptCallQueue callQueue = GetGame().GetCallqueue();
			if (callQueue)
				callQueue.Remove(UpdateCountdown);
		}
	}

	//------------------------------------------------------------------------------------------------
	protected void SendResponse(bool accept, bool ignoreSender)
	{
		if (m_bResponded)
			return;
		m_bResponded = true;

		PS_PlayableControllerComponent playableController = PS_PlayableManager.GetPlayableController();
		if (playableController)
			playableController.RespondSlotSwap_C(m_iRequestId, accept, ignoreSender);
	}

	//------------------------------------------------------------------------------------------------
	override protected void OnConfirm()
	{
		SendResponse(true, false);
		super.OnConfirm();
	}

	//------------------------------------------------------------------------------------------------
	override protected void OnCancel()
	{
		bool ignoreSender = false;
		if (m_IgnoreButton)
			ignoreSender = m_IgnoreButton.IsToggled();

		SendResponse(false, ignoreSender);
		super.OnCancel();
	}

	//------------------------------------------------------------------------------------------------
	override void OnMenuClose()
	{
		if (GetGame())
		{
			ScriptCallQueue callQueue = GetGame().GetCallqueue();
			if (callQueue)
				callQueue.Remove(UpdateCountdown);
		}
		if (m_IgnoreButton)
			m_IgnoreButton.m_OnToggled.Remove(OnIgnoreToggled);
		if (s_ActiveDialog == this)
			s_ActiveDialog = null;

		super.OnMenuClose();
	}
}
