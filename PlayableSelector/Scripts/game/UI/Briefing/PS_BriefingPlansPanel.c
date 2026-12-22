/**
 * @brief Controller for the briefing saved-plans dock button and collapsible popup window.
 *
 * Layout hierarchy (BriefingPlansPanel.layout):
 * - PlansDockButton: bottom-right toggle bar (240x36) visible to group leaders / faction commanders only.
 * - PlansWindow: compact 480x172 panel docked directly below VoiceChatFrame so the map stays unobstructed;
 *   contains HeaderRow (Title + Close), PlansScroll -> PlansList (BriefingPlanRow items),
 *   ActionRow (PlanNameEditBox + 7 icon buttons: SaveNew, Overwrite, LoadLocal, Publish, Copy, Paste, Delete), and StatusText.
 * - ButtonTooltip: Z-ordered floating overlay positioned above the hovered PS_BriefingPlanIconButton via DPIUnscale.
 *
 * @note Plans persist per mission key in $profile:PS_SavedPlans.json.
 * @note Network publish enforces MAX_SERVER_MARKERS (100) and paces map-line RPCs at PUBLISH_LINE_INTERVAL_MS (420 ms)
 *       to avoid server anti-spam rejection.
 * @note IsCursorOverActivePanel() and IsEditingText() are queried by map marker/line UIs and PS_BriefingMapMenu
 *       to prevent map clicks and Escape/Chat hotkeys from bleeding through the panel.
 */
class PS_BriefingPlansPanel : ScriptedWidgetComponent
{
	protected static const ResourceName ROW_LAYOUT = "{6E4A7B2020000000}UI/Map/BriefingPlanRow.layout";
	protected static const ResourceName IMAGESET_PS = "{F3A9B47F55BE8D2B}UI/Textures/Icons/PS_Atlas_x64.imageset";
	protected static const int MAX_SERVER_MARKERS = 100;
	protected static const int PUBLISH_LINE_INTERVAL_MS = 420;

	protected static PS_BriefingPlansPanel s_ActivePanel;

	protected Widget m_wRoot;
	protected Widget m_wWindow;
	protected SCR_ButtonBaseComponent m_hDockButton;
	protected ImageWidget m_wDockArrow;
	protected PS_BriefingPlanIconButton m_hCloseButton;

	protected VerticalLayoutWidget m_wPlansList;
	protected TextWidget m_wEmptyText;
	protected SCR_EditBoxComponent m_hNameEditBox;

	protected PS_BriefingPlanIconButton m_hSaveNewButton;
	protected PS_BriefingPlanIconButton m_hOverwriteButton;
	protected PS_BriefingPlanIconButton m_hLoadLocalButton;
	protected PS_BriefingPlanIconButton m_hPublishButton;
	protected PS_BriefingPlanIconButton m_hCopyButton;
	protected PS_BriefingPlanIconButton m_hPasteButton;
	protected PS_BriefingPlanIconButton m_hDeleteButton;
	protected TextWidget m_wStatusText;
	protected Widget m_wButtonTooltip;
	protected TextWidget m_wButtonTooltipText;

	protected ref array<PS_BriefingPlanEntry> m_aPlans = {};
	protected ref array<PS_BriefingPlanRow> m_aRows = {};
	protected PS_BriefingPlanEntry m_SelectedPlan;

	protected bool m_bAllowed;
	protected bool m_bWindowOpen;
	protected bool m_bPublishing;

	protected ref array<ref PS_BriefingPlanLineData> m_aPublishQueue = {};
	protected int m_iPublishIndex;
	protected int m_iPublishedMarkers;
	protected int m_iPublishedLines;
	protected int m_iDowngradedLines;
	protected int m_iSkippedLines;

	static PS_BriefingPlansPanel GetActivePanel()
	{
		return s_ActivePanel;
	}

	static bool IsCursorOverActivePanel()
	{
		if (!s_ActivePanel)
			return false;

		int mouseX, mouseY;
		WidgetManager.GetMousePos(mouseX, mouseY);
		return s_ActivePanel.ContainsScreenPoint(mouseX, mouseY);
	}

	static bool CanLocalPlayerUsePlans()
	{
		PlayerController pc = GetGame().GetPlayerController();
		if (!pc)
			return false;

		int playerId = pc.GetPlayerId();
		if (playerId <= 0)
			return false;

		PS_PlayableManager pm = PS_PlayableManager.GetInstance();
		if (!pm)
			return false;

		return pm.IsPlayerGroupLeader(playerId) || pm.IsPlayerFactionCommander(playerId);
	}

	override void HandlerAttached(Widget w)
	{
		super.HandlerAttached(w);

		m_wRoot = w;
		m_wWindow = w.FindAnyWidget("PlansWindow");
		m_wDockArrow = ImageWidget.Cast(w.FindAnyWidget("DockArrow"));
		m_wPlansList = VerticalLayoutWidget.Cast(w.FindAnyWidget("PlansList"));
		m_wEmptyText = TextWidget.Cast(w.FindAnyWidget("EmptyListText"));
		m_wStatusText = TextWidget.Cast(w.FindAnyWidget("StatusText"));
		m_wButtonTooltip = w.FindAnyWidget("ButtonTooltip");
		m_wButtonTooltipText = TextWidget.Cast(w.FindAnyWidget("ButtonTooltipText"));
		HideButtonTooltip();

		Widget dockWidget = w.FindAnyWidget("PlansDockButton");
		if (dockWidget)
		{
			m_hDockButton = SCR_ButtonBaseComponent.Cast(dockWidget.FindHandler(SCR_ButtonBaseComponent));
			if (m_hDockButton)
				m_hDockButton.m_OnClicked.Insert(OnDockClicked);
		}

		m_hCloseButton = FindIconButton("CloseWindowButton");
		if (m_hCloseButton)
		{
			m_hCloseButton.m_OnClicked.Insert(OnCloseClicked);
			m_hCloseButton.m_OnTooltipHover.Insert(OnIconButtonHover);
		}

		m_hSaveNewButton = FindIconButton("SaveNewButton");
		if (m_hSaveNewButton)
		{
			m_hSaveNewButton.m_OnClicked.Insert(OnSaveNewClicked);
			m_hSaveNewButton.m_OnTooltipHover.Insert(OnIconButtonHover);
		}

		m_hOverwriteButton = FindIconButton("OverwriteButton");
		if (m_hOverwriteButton)
		{
			m_hOverwriteButton.m_OnClicked.Insert(OnOverwriteClicked);
			m_hOverwriteButton.m_OnTooltipHover.Insert(OnIconButtonHover);
		}

		m_hLoadLocalButton = FindIconButton("LoadLocalButton");
		if (m_hLoadLocalButton)
		{
			m_hLoadLocalButton.m_OnClicked.Insert(OnLoadLocalClicked);
			m_hLoadLocalButton.m_OnTooltipHover.Insert(OnIconButtonHover);
		}

		m_hPublishButton = FindIconButton("PublishNetworkButton");
		if (m_hPublishButton)
		{
			m_hPublishButton.m_OnClicked.Insert(OnPublishClicked);
			m_hPublishButton.m_OnTooltipHover.Insert(OnIconButtonHover);
		}

		m_hCopyButton = FindIconButton("CopyPlanButton");
		if (m_hCopyButton)
		{
			m_hCopyButton.m_OnClicked.Insert(OnCopyClicked);
			m_hCopyButton.m_OnTooltipHover.Insert(OnIconButtonHover);
		}

		m_hPasteButton = FindIconButton("PastePlanButton");
		if (m_hPasteButton)
		{
			m_hPasteButton.m_OnClicked.Insert(OnPasteClicked);
			m_hPasteButton.m_OnTooltipHover.Insert(OnIconButtonHover);
		}

		m_hDeleteButton = FindIconButton("DeletePlanButton");
		if (m_hDeleteButton)
		{
			m_hDeleteButton.m_OnClicked.Insert(OnDeleteClicked);
			m_hDeleteButton.m_OnTooltipHover.Insert(OnIconButtonHover);
		}

		Widget editRoot = w.FindAnyWidget("PlanNameEditBox");
		if (editRoot)
			m_hNameEditBox = SCR_EditBoxComponent.Cast(editRoot.FindHandler(SCR_EditBoxComponent));

		s_ActivePanel = this;

		SetWindowOpen(false);
		RefreshAccess();
		ReloadPlansList();
	}

	override void HandlerDeattached(Widget w)
	{
		Destroy();
		super.HandlerDeattached(w);
	}

	void Destroy()
	{
		if (s_ActivePanel == this)
			s_ActivePanel = null;

		CancelPublishQueue();
		HideButtonTooltip();

		if (m_hDockButton)
			m_hDockButton.m_OnClicked.Remove(OnDockClicked);
		if (m_hCloseButton)
		{
			m_hCloseButton.m_OnClicked.Remove(OnCloseClicked);
			m_hCloseButton.m_OnTooltipHover.Remove(OnIconButtonHover);
		}
		if (m_hSaveNewButton)
		{
			m_hSaveNewButton.m_OnClicked.Remove(OnSaveNewClicked);
			m_hSaveNewButton.m_OnTooltipHover.Remove(OnIconButtonHover);
		}
		if (m_hOverwriteButton)
		{
			m_hOverwriteButton.m_OnClicked.Remove(OnOverwriteClicked);
			m_hOverwriteButton.m_OnTooltipHover.Remove(OnIconButtonHover);
		}
		if (m_hLoadLocalButton)
		{
			m_hLoadLocalButton.m_OnClicked.Remove(OnLoadLocalClicked);
			m_hLoadLocalButton.m_OnTooltipHover.Remove(OnIconButtonHover);
		}
		if (m_hPublishButton)
		{
			m_hPublishButton.m_OnClicked.Remove(OnPublishClicked);
			m_hPublishButton.m_OnTooltipHover.Remove(OnIconButtonHover);
		}
		if (m_hCopyButton)
		{
			m_hCopyButton.m_OnClicked.Remove(OnCopyClicked);
			m_hCopyButton.m_OnTooltipHover.Remove(OnIconButtonHover);
		}
		if (m_hPasteButton)
		{
			m_hPasteButton.m_OnClicked.Remove(OnPasteClicked);
			m_hPasteButton.m_OnTooltipHover.Remove(OnIconButtonHover);
		}
		if (m_hDeleteButton)
		{
			m_hDeleteButton.m_OnClicked.Remove(OnDeleteClicked);
			m_hDeleteButton.m_OnTooltipHover.Remove(OnIconButtonHover);
		}

		ClearRows();
		m_SelectedPlan = null;
	}

	protected PS_BriefingPlanIconButton FindIconButton(string widgetName)
	{
		if (!m_wRoot)
			return null;

		Widget bw = m_wRoot.FindAnyWidget(widgetName);
		if (!bw)
			return null;

		return PS_BriefingPlanIconButton.Cast(bw.FindHandler(PS_BriefingPlanIconButton));
	}

	bool IsWindowOpen()
	{
		return m_bAllowed && m_bWindowOpen && m_wWindow && m_wWindow.IsVisible();
	}

	bool IsTextInputFocused()
	{
		if (m_hNameEditBox && m_hNameEditBox.IsInWriteMode())
			return true;

		WorkspaceWidget workspace = GetGame().GetWorkspace();
		if (!workspace || !m_wRoot)
			return false;

		Widget focused = workspace.GetFocusedWidget();
		while (focused)
		{
			if (focused == m_wRoot && (EditBoxWidget.Cast(workspace.GetFocusedWidget()) || MultilineEditBoxWidget.Cast(workspace.GetFocusedWidget())))
				return true;
			focused = focused.GetParent();
		}

		return false;
	}

	bool ContainsScreenPoint(float screenX, float screenY)
	{
		if (!m_bAllowed || !m_wRoot || !m_wRoot.IsVisible())
			return false;

		if (m_hDockButton && m_hDockButton.GetRootWidget() && IsPointInWidget(m_hDockButton.GetRootWidget(), screenX, screenY))
			return true;

		if (m_bWindowOpen && m_wWindow && m_wWindow.IsVisible() && IsPointInWidget(m_wWindow, screenX, screenY))
			return true;

		return false;
	}

	protected bool IsPointInWidget(notnull Widget w, float screenX, float screenY)
	{
		float wx, wy, ww, wh;
		w.GetScreenPos(wx, wy);
		w.GetScreenSize(ww, wh);
		return screenX >= wx && screenX <= wx + ww && screenY >= wy && screenY <= wy + wh;
	}

	void RefreshAccess()
	{
		bool allowed = CanLocalPlayerUsePlans();
		if (allowed == m_bAllowed && m_wRoot)
			return;

		m_bAllowed = allowed;
		if (m_wRoot)
			m_wRoot.SetVisible(m_bAllowed);

		if (!m_bAllowed)
		{
			CancelPublishQueue();
			SetWindowOpen(false);
		}
	}

	void CloseWindow()
	{
		SetWindowOpen(false);
	}

	protected void SetWindowOpen(bool open)
	{
		if (!m_bAllowed)
			open = false;

		m_bWindowOpen = open;
		if (m_wWindow)
			m_wWindow.SetVisible(open);

		if (m_wDockArrow)
		{
			if (open)
				m_wDockArrow.LoadImageFromSet(0, IMAGESET_PS, "Fold");
			else
				m_wDockArrow.LoadImageFromSet(0, IMAGESET_PS, "Unfold");
		}

		if (open)
		{
			ReloadPlansList();
			SetStatus(string.Empty);
		}
		else
		{
			HideButtonTooltip();
		}
	}

	protected void HideButtonTooltip()
	{
		if (m_wButtonTooltip)
			m_wButtonTooltip.SetVisible(false);
	}

	protected void OnIconButtonHover(PS_BriefingPlanIconButton button, bool hovered)
	{
		if (!hovered || !button || !IsWindowOpen() || !m_wButtonTooltip || !m_wButtonTooltipText || !m_wRoot)
		{
			HideButtonTooltip();
			return;
		}

		string key = button.GetTooltipKey();
		if (key.IsEmpty())
		{
			HideButtonTooltip();
			return;
		}

		Widget btnWidget = button.GetRootWidget();
		WorkspaceWidget workspace = GetGame().GetWorkspace();
		if (!btnWidget || !workspace)
		{
			HideButtonTooltip();
			return;
		}

		m_wButtonTooltipText.SetTextFormat("%1", WidgetManager.Translate(key));
		m_wButtonTooltip.SetVisible(true);
		m_wButtonTooltip.Update();

		float rootX, rootY, rootW, rootH;
		m_wRoot.GetScreenPos(rootX, rootY);
		m_wRoot.GetScreenSize(rootW, rootH);

		float btnX, btnY, btnW, btnH;
		btnWidget.GetScreenPos(btnX, btnY);
		btnWidget.GetScreenSize(btnW, btnH);

		float tipW, tipH;
		m_wButtonTooltip.GetScreenSize(tipW, tipH);
		if (tipW <= 0.0)
			tipW = 140.0;
		if (tipH <= 0.0)
			tipH = 24.0;

		float posX = workspace.DPIUnscale(btnX - rootX + (btnW - tipW) * 0.5);
		float posY = workspace.DPIUnscale(btnY - rootY - tipH) - 4.0;

		float maxX = workspace.DPIUnscale(rootW - tipW);
		if (posX < 0.0)
			posX = 0.0;
		else if (maxX > 0.0 && posX > maxX)
			posX = maxX;

		if (posY < 0.0)
			posY = workspace.DPIUnscale(btnY - rootY + btnH) + 4.0;

		FrameSlot.SetPos(m_wButtonTooltip, posX, posY);
	}

	protected void ReloadPlansList()
	{
		PS_BriefingPlansStore store = PS_BriefingPlansStore.Get();
		store.GetPlansForCurrentMission(m_aPlans);

		if (m_SelectedPlan && m_aPlans.Find(m_SelectedPlan) < 0)
			m_SelectedPlan = null;

		if (!m_SelectedPlan && !m_aPlans.IsEmpty())
			m_SelectedPlan = m_aPlans[0];

		RebuildRows();
		UpdateButtonsState();
	}

	protected void ClearRows()
	{
		foreach (PS_BriefingPlanRow row : m_aRows)
		{
			if (!row)
				continue;

			row.m_OnClicked.Remove(OnRowClicked);
			Widget rw = row.GetRootWidget();
			if (rw)
				rw.RemoveFromHierarchy();
		}
		m_aRows.Clear();
	}

	protected void RebuildRows()
	{
		ClearRows();

		if (m_wEmptyText)
			m_wEmptyText.SetVisible(m_aPlans.IsEmpty());

		if (!m_wPlansList)
			return;

		WorkspaceWidget workspace = GetGame().GetWorkspace();
		if (!workspace)
			return;

		foreach (PS_BriefingPlanEntry plan : m_aPlans)
		{
			if (!plan)
				continue;

			Widget rowWidget = workspace.CreateWidgets(ROW_LAYOUT, m_wPlansList);
			if (!rowWidget)
				continue;

			Widget btnWidget = rowWidget.FindAnyWidget("PlanRowButton");
			PS_BriefingPlanRow row = null;
			if (btnWidget)
				row = PS_BriefingPlanRow.Cast(btnWidget.FindHandler(PS_BriefingPlanRow));
			if (!row)
				row = PS_BriefingPlanRow.Cast(rowWidget.FindHandler(PS_BriefingPlanRow));
			if (!row)
			{
				rowWidget.RemoveFromHierarchy();
				continue;
			}

			row.Setup(plan, plan == m_SelectedPlan);
			row.m_OnClicked.Insert(OnRowClicked);
			m_aRows.Insert(row);
		}
	}

	protected void UpdateRowsSelection()
	{
		foreach (PS_BriefingPlanRow row : m_aRows)
		{
			if (row)
				row.SetSelectedState(row.GetPlan() == m_SelectedPlan);
		}
	}

	protected void UpdateButtonsState()
	{
		bool hasSelection = (m_SelectedPlan != null);
		bool idle = !m_bPublishing;

		SetIconButtonEnabled(m_hSaveNewButton, idle);
		SetIconButtonEnabled(m_hOverwriteButton, idle && hasSelection);
		SetIconButtonEnabled(m_hLoadLocalButton, idle && hasSelection);
		SetIconButtonEnabled(m_hPublishButton, idle && hasSelection);
		SetIconButtonEnabled(m_hCopyButton, hasSelection);
		SetIconButtonEnabled(m_hPasteButton, idle);
		SetIconButtonEnabled(m_hDeleteButton, idle && hasSelection);
	}

	protected void SetIconButtonEnabled(PS_BriefingPlanIconButton btn, bool enabled)
	{
		if (!btn)
			return;

		btn.SetEnabled(enabled, false);
		Widget rw = btn.GetRootWidget();
		if (rw)
		{
			if (enabled)
				rw.SetOpacity(1.0);
			else
				rw.SetOpacity(0.35);
		}
	}

	protected void SetStatus(string text)
	{
		if (m_wStatusText)
			m_wStatusText.SetText(text);
	}

	protected void SetStatusTranslated(string key)
	{
		if (m_wStatusText)
			m_wStatusText.SetText(WidgetManager.Translate(key));
	}

	protected int GetLocalPlayerId()
	{
		PlayerController pc = GetGame().GetPlayerController();
		if (!pc)
			return 0;
		return pc.GetPlayerId();
	}

	protected void CollectOwnMarkers(out notnull array<ref PS_BriefingPlanMarkerData> outMarkers)
	{
		outMarkers.Clear();

		SCR_MapMarkerManagerComponent markerMgr = SCR_MapMarkerManagerComponent.GetInstance();
		int myId = GetLocalPlayerId();
		if (!markerMgr || myId <= 0)
			return;

		array<SCR_MapMarkerBase> markers = markerMgr.GetStaticMarkers();
		if (!markers)
			return;

		foreach (SCR_MapMarkerBase marker : markers)
		{
			if (!marker || marker.GetMarkerOwnerID() != myId)
				continue;

			SCR_EMapMarkerType mType = marker.GetType();
			if (mType != SCR_EMapMarkerType.PLACED_CUSTOM && mType != SCR_EMapMarkerType.PLACED_MILITARY)
				continue;

			outMarkers.Insert(PS_BriefingPlanMarkerData.FromMarker(marker));
		}
	}

	protected int CountOwnServerMarkers()
	{
		SCR_MapMarkerManagerComponent markerMgr = SCR_MapMarkerManagerComponent.GetInstance();
		int myId = GetLocalPlayerId();
		if (!markerMgr || myId <= 0)
			return 0;

		array<SCR_MapMarkerBase> markers = markerMgr.GetStaticMarkers();
		if (!markers)
			return 0;

		int count = 0;
		foreach (SCR_MapMarkerBase marker : markers)
		{
			if (!marker || marker.GetMarkerID() == -1 || marker.GetMarkerOwnerID() != myId)
				continue;

			SCR_EMapMarkerType mType = marker.GetType();
			if (mType == SCR_EMapMarkerType.PLACED_CUSTOM || mType == SCR_EMapMarkerType.PLACED_MILITARY)
				count++;
		}

		return count;
	}

	protected void CollectCurrentState(out notnull array<ref PS_BriefingPlanMarkerData> markers, out notnull array<ref PS_BriefingPlanLineData> lines)
	{
		CollectOwnMarkers(markers);
		lines.Clear();

		PS_BriefingPlanLinesBridge bridge = PS_BriefingPlanLinesBridge.Get();
		if (bridge)
			bridge.CollectOwnLines(lines);
	}

	protected void OnDockClicked(SCR_ButtonBaseComponent button)
	{
		SetWindowOpen(!m_bWindowOpen);
	}

	protected void OnCloseClicked(SCR_ButtonBaseComponent button)
	{
		SetWindowOpen(false);
	}

	protected void OnRowClicked(SCR_ButtonBaseComponent button)
	{
		PS_BriefingPlanRow row = PS_BriefingPlanRow.Cast(button);
		if (!row)
			return;

		m_SelectedPlan = row.GetPlan();
		UpdateRowsSelection();
		UpdateButtonsState();

		if (m_SelectedPlan && m_hNameEditBox)
			m_hNameEditBox.SetValue(m_SelectedPlan.m_sName);
	}

	protected void OnSaveNewClicked(SCR_ButtonBaseComponent button)
	{
		if (m_bPublishing)
			return;

		array<ref PS_BriefingPlanMarkerData> markers = {};
		array<ref PS_BriefingPlanLineData> lines = {};
		CollectCurrentState(markers, lines);

		if (markers.IsEmpty() && lines.IsEmpty())
		{
			SetStatusTranslated("#PS-Briefing_PlansErrorNothingToSave");
			return;
		}

		string rawName;
		if (m_hNameEditBox)
			rawName = m_hNameEditBox.GetValue();

		PS_BriefingPlanEntry created;
		if (!PS_BriefingPlansStore.Get().SaveNewPlan(rawName, markers, lines, created))
		{
			SetStatusTranslated("#PS-Briefing_PlansErrorNothingToSave");
			return;
		}

		m_SelectedPlan = created;
		ReloadPlansList();
		if (created)
			SetStatus(WidgetManager.Translate("#PS-Briefing_PlansStatusSaved", created.GetMarkerCount().ToString(), created.GetLineCount().ToString()));
	}

	protected void OnOverwriteClicked(SCR_ButtonBaseComponent button)
	{
		if (m_bPublishing || !m_SelectedPlan)
			return;

		array<ref PS_BriefingPlanMarkerData> markers = {};
		array<ref PS_BriefingPlanLineData> lines = {};
		CollectCurrentState(markers, lines);

		if (markers.IsEmpty() && lines.IsEmpty())
		{
			SetStatusTranslated("#PS-Briefing_PlansErrorNothingToSave");
			return;
		}

		if (PS_BriefingPlansStore.Get().OverwritePlan(m_SelectedPlan, markers, lines))
		{
			ReloadPlansList();
			SetStatus(WidgetManager.Translate("#PS-Briefing_PlansStatusSaved", m_SelectedPlan.GetMarkerCount().ToString(), m_SelectedPlan.GetLineCount().ToString()));
		}
	}

	protected void OnDeleteClicked(SCR_ButtonBaseComponent button)
	{
		if (m_bPublishing || !m_SelectedPlan)
			return;

		if (PS_BriefingPlansStore.Get().DeletePlan(m_SelectedPlan))
		{
			m_SelectedPlan = null;
			ReloadPlansList();
			SetStatusTranslated("#PS-Briefing_PlansStatusDeleted");
		}
	}

	protected void OnLoadLocalClicked(SCR_ButtonBaseComponent button)
	{
		if (m_bPublishing || !m_SelectedPlan)
			return;

		SCR_MapMarkerManagerComponent markerMgr = SCR_MapMarkerManagerComponent.GetInstance();
		int addedMarkers = 0;
		if (markerMgr && m_SelectedPlan.m_aMarkers)
		{
			foreach (PS_BriefingPlanMarkerData markerData : m_SelectedPlan.m_aMarkers)
			{
				if (!markerData)
					continue;

				SCR_MapMarkerBase marker = markerData.ToMarker(false);
				if (!marker)
					continue;

				markerMgr.InsertStaticMarker(marker, true, false);
				addedMarkers++;
			}
		}

		int addedLines = 0;
		PS_BriefingPlanLinesBridge bridge = PS_BriefingPlanLinesBridge.Get();
		if (bridge && m_SelectedPlan.m_aLines)
			addedLines = bridge.ApplyLinesLocal(m_SelectedPlan.m_aLines);

		SetStatus(WidgetManager.Translate("#PS-Briefing_PlansStatusLoadedLocal", addedMarkers.ToString(), addedLines.ToString()));
	}

	protected void OnPublishClicked(SCR_ButtonBaseComponent button)
	{
		if (m_bPublishing || !m_SelectedPlan)
			return;

		if (!CanLocalPlayerUsePlans() || !SCR_MapMarkersUI.PS_CanLocalPlayerPlaceMarkers())
		{
			SetStatusTranslated("#PS-Briefing_PlansErrorNoPermission");
			return;
		}

		int myId = GetLocalPlayerId();
		if (myId <= 0 || !SCR_FactionManager.SGetPlayerFaction(myId))
		{
			SetStatusTranslated("#PS-Briefing_PlansErrorNoFaction");
			return;
		}

		SCR_MapMarkerManagerComponent markerMgr = SCR_MapMarkerManagerComponent.GetInstance();
		int markerCount = m_SelectedPlan.GetMarkerCount();
		if (markerCount > 0)
		{
			if (!markerMgr)
			{
				SetStatusTranslated("#PS-Briefing_PlansErrorNoPermission");
				return;
			}

			int existingMarkers = CountOwnServerMarkers();
			if (existingMarkers + markerCount > MAX_SERVER_MARKERS)
			{
				int freeMarkers = Math.Max(0, MAX_SERVER_MARKERS - existingMarkers);
				SetStatus(WidgetManager.Translate("#PS-Briefing_PlansErrorMarkerLimit", freeMarkers.ToString(), markerCount.ToString()));
				return;
			}
		}

		PS_BriefingPlanLinesBridge bridge = PS_BriefingPlanLinesBridge.Get();
		int netLinesToSend = 0;
		if (bridge && m_SelectedPlan.m_aLines)
		{
			foreach (PS_BriefingPlanLineData lineCheck : m_SelectedPlan.m_aLines)
			{
				if (lineCheck)
					netLinesToSend++;
			}

			if (netLinesToSend > 0)
			{
				int ownLines, maxLines;
				bridge.GetServerLimits(ownLines, maxLines);
				if (maxLines > 0 && ownLines + netLinesToSend > maxLines)
				{
					int freeLines = Math.Max(0, maxLines - ownLines);
					SetStatus(WidgetManager.Translate("#PS-Briefing_PlansErrorLineLimit", freeLines.ToString(), netLinesToSend.ToString()));
					return;
				}
			}
		}

		m_iPublishedMarkers = 0;
		if (markerMgr && m_SelectedPlan.m_aMarkers)
		{
			foreach (PS_BriefingPlanMarkerData markerData : m_SelectedPlan.m_aMarkers)
			{
				if (!markerData)
					continue;

				SCR_MapMarkerBase marker = markerData.ToMarker(true);
				if (!marker)
					continue;

				markerMgr.InsertStaticMarker(marker, false, false);
				m_iPublishedMarkers++;
			}
		}

		m_aPublishQueue.Clear();
		m_iPublishIndex = 0;
		m_iPublishedLines = 0;
		m_iDowngradedLines = 0;
		m_iSkippedLines = 0;

		if (bridge && m_SelectedPlan.m_aLines && !m_SelectedPlan.m_aLines.IsEmpty())
		{
			foreach (PS_BriefingPlanLineData lineData : m_SelectedPlan.m_aLines)
			{
				if (lineData)
					m_aPublishQueue.Insert(lineData.CopyData());
			}
		}

		if (m_aPublishQueue.IsEmpty())
		{
			SetStatus(WidgetManager.Translate("#PS-Briefing_PlansStatusPublished", m_iPublishedMarkers.ToString(), "0"));
			return;
		}

		m_bPublishing = true;
		UpdateButtonsState();
		PublishNextLine();
	}

	protected void PublishNextLine()
	{
		if (!m_bPublishing)
			return;

		PS_BriefingPlanLinesBridge bridge = PS_BriefingPlanLinesBridge.Get();
		if (!bridge || !CanLocalPlayerUsePlans() || !SCR_MapMarkersUI.PS_CanLocalPlayerPlaceMarkers())
		{
			CancelPublishQueue();
			SetStatusTranslated("#PS-Briefing_PlansErrorNoPermission");
			return;
		}

		if (m_iPublishIndex >= m_aPublishQueue.Count())
		{
			FinishPublishQueue();
			return;
		}

		PS_BriefingPlanLineData lineData = m_aPublishQueue[m_iPublishIndex];
		m_iPublishIndex++;

		bool downgraded = false;
		int sendResult = bridge.SendLineToServer(lineData, downgraded);
		if (sendResult == 0)
		{
			m_iPublishedLines++;
			if (downgraded)
				m_iDowngradedLines++;
		}
		else
		{
			m_iSkippedLines++;
		}

		if (m_iPublishIndex >= m_aPublishQueue.Count())
		{
			FinishPublishQueue();
			return;
		}

		SetStatus(WidgetManager.Translate("#PS-Briefing_PlansPublishProgress", m_iPublishIndex.ToString(), m_aPublishQueue.Count().ToString()));
		if (GetGame() && GetGame().GetCallqueue())
			GetGame().GetCallqueue().CallLater(PublishNextLine, PUBLISH_LINE_INTERVAL_MS, false);
	}

	protected void FinishPublishQueue()
	{
		m_bPublishing = false;
		m_aPublishQueue.Clear();
		m_iPublishIndex = 0;
		UpdateButtonsState();

		if (m_iSkippedLines > 0)
			SetStatus(WidgetManager.Translate("#PS-Briefing_PlansStatusPublishedSkipped", m_iPublishedMarkers.ToString(), m_iPublishedLines.ToString(), m_iSkippedLines.ToString()));
		else
			SetStatus(WidgetManager.Translate("#PS-Briefing_PlansStatusPublished", m_iPublishedMarkers.ToString(), m_iPublishedLines.ToString()));
	}

	protected void CancelPublishQueue()
	{
		if (GetGame() && GetGame().GetCallqueue())
			GetGame().GetCallqueue().Remove(PublishNextLine);

		m_bPublishing = false;
		m_aPublishQueue.Clear();
		m_iPublishIndex = 0;
		UpdateButtonsState();
	}

	protected void OnCopyClicked(SCR_ButtonBaseComponent button)
	{
		if (!m_SelectedPlan)
			return;

		string json = PS_BriefingPlansStore.ExportPlanToJson(m_SelectedPlan);
		if (json.IsEmpty())
			return;

		System.ExportToClipboard(json);
		SetStatusTranslated("#PS-Briefing_PlansStatusCopied");
	}

	protected void OnPasteClicked(SCR_ButtonBaseComponent button)
	{
		if (m_bPublishing)
			return;

		string clipboard = System.ImportFromClipboard();
		string missionKey = PS_BriefingPlansStore.GetCurrentMissionKey();
		PS_BriefingPlanEntry parsed;
		string errorKey;
		if (!PS_BriefingPlansStore.ImportPlanFromJson(clipboard, missionKey, parsed, errorKey))
		{
			SetStatusTranslated(errorKey);
			return;
		}

		PS_BriefingPlanEntry created;
		if (!PS_BriefingPlansStore.Get().ImportEntryAsNew(parsed, created))
		{
			SetStatusTranslated("#PS-Briefing_PlansErrorInvalidJson");
			return;
		}

		m_SelectedPlan = created;
		ReloadPlansList();
		if (created)
			SetStatus(WidgetManager.Translate("#PS-Briefing_PlansStatusImported", created.m_sName));
	}
}
