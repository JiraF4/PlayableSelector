// Displays 3D character uniform previews for allied and enemy factions (Commander, Machinegunner, Rifleman, Sniper).

class PS_UniformQueueEntry
{
	string m_sHeaderTitle;
	PS_PlayableContainer m_Slot;
}

class PS_MissionDescriptionUniformsUI : PS_MissionDescriptionContentUI
{
	protected static const ResourceName CARD_LAYOUT = "{A8D4102F5C7E9B11}UI/MissionDescription/UniformCard.layout";
	protected static const ResourceName HEADER_LAYOUT = "{A8D4102F5C7E9B12}UI/MissionDescription/UniformSectionHeader.layout";
	protected static const ResourceName ROW_LAYOUT = "{A8D4102F5C7E9B13}UI/MissionDescription/UniformRow.layout";
	protected static const ResourceName PREVIEW_MANAGER_PREFAB = "{9F18C476AB860F3B}Prefabs/World/Game/ItemPreviewManager.et";
	protected static const int CARDS_PER_FRAME = 3;
	protected static const int PREVIEW_MAX_LIFETIME_MS = 300000;

	protected VerticalLayoutWidget m_wContentLayout;
	protected ref array<ref PS_UniformQueueEntry> m_aPendingQueue = {};
	protected int m_iPendingIndex;
	protected Widget m_wCurrentRow;
	protected int m_iCurrentRowCol;
	protected PS_PlayableManager m_CachedPlayableManager;
	protected ItemPreviewManagerEntity m_CachedPreviewManager;

	override void HandlerAttached(Widget w)
	{
		super.HandlerAttached(w);
		m_wContentLayout = VerticalLayoutWidget.Cast(w.FindAnyWidget("ContentLayout"));
	}

	override void HandlerDeattached(Widget w)
	{
		CancelPendingQueue();
		m_CachedPlayableManager = null;
		m_CachedPreviewManager = null;
		super.HandlerDeattached(w);
	}

	override void SetMissionDescription(PS_MissionDescription description)
	{
		super.SetMissionDescription(description);
		PopulateUniforms();
	}

	protected void CancelPendingQueue()
	{
		if (GetGame() && GetGame().GetCallqueue())
			GetGame().GetCallqueue().Remove(ProcessPendingQueue);
		if (m_aPendingQueue)
			m_aPendingQueue.Clear();
		m_iPendingIndex = 0;
		m_wCurrentRow = null;
		m_iCurrentRowCol = 0;
	}

	protected static FactionKey GetLocalFactionKey()
	{
		PS_PlayableManager playableManager = PS_PlayableManager.GetInstance();
		PlayerController pc = GetGame().GetPlayerController();
		if (!playableManager || !pc)
			return "";

		return playableManager.GetPlayerFactionKey(pc.GetPlayerId());
	}

	static bool HasAnyCards(FactionKey viewerFactionKey)
	{
		PS_GameModeCoop mode = PS_GameModeCoop.Cast(GetGame().GetGameMode());
		if (mode && !mode.IsBriefingUniformsEnabled())
			return false;

		PS_PlayableManager playableManager = PS_PlayableManager.GetInstance();
		if (!playableManager)
			return false;

		array<PS_PlayableContainer> sorted = playableManager.GetPlayablesSorted();
		if (!sorted || sorted.Count() == 0)
			return false;

		foreach (PS_PlayableContainer slot : sorted)
		{
			if (!slot)
				continue;
			if (playableManager.GetPlayerByPlayable(slot.GetRplId()) == -2)
				continue;
			if (slot.GetFactionKey() != "")
				return true;
		}

		return false;
	}

	protected void PopulateUniforms()
	{
		CancelPendingQueue();
		if (!m_wContentLayout)
			return;

		while (m_wContentLayout.GetChildren())
		{
			m_wContentLayout.GetChildren().RemoveFromHierarchy();
		}

		PS_PlayableManager playableManager = PS_PlayableManager.GetInstance();
		if (!playableManager)
			return;

		array<PS_PlayableContainer> sorted = playableManager.GetPlayablesSorted();
		if (!sorted || sorted.Count() == 0)
			return;

		FactionKey viewerFactionKey = GetLocalFactionKey();
		SCR_FactionManager factionMgr = SCR_FactionManager.Cast(GetGame().GetFactionManager());
		SCR_Faction viewerFaction = null;
		if (factionMgr && viewerFactionKey != "")
			viewerFaction = SCR_Faction.Cast(factionMgr.GetFactionByKey(viewerFactionKey));

		array<FactionKey> alliedFactions = {};
		array<FactionKey> enemyFactions = {};

		foreach (PS_PlayableContainer slot : sorted)
		{
			if (!slot)
				continue;
			if (playableManager.GetPlayerByPlayable(slot.GetRplId()) == -2)
				continue;

			FactionKey fk = slot.GetFactionKey();
			if (fk == "")
				continue;
			if (alliedFactions.Contains(fk) || enemyFactions.Contains(fk))
				continue;

			if (viewerFactionKey == "")
			{
				alliedFactions.Insert(fk);
			}
			else if (IsAlliedFaction(fk, viewerFactionKey, factionMgr, viewerFaction))
			{
				if (fk == viewerFactionKey)
					alliedFactions.InsertAt(fk, 0);
				else
					alliedFactions.Insert(fk);
			}
			else
			{
				enemyFactions.Insert(fk);
			}
		}

		m_CachedPlayableManager = playableManager;
		m_CachedPreviewManager = EnsurePreviewManager();

		if (viewerFactionKey == "")
		{
			foreach (FactionKey fk : alliedFactions)
			{
				EnqueueFactionBlock(GetFactionDisplayName(fk, factionMgr), fk, sorted, playableManager);
			}
			StartPendingQueue();
			return;
		}

		if (alliedFactions.Count() > 0)
		{
			string alliesTitle = WidgetManager.Translate("#PS-Uniforms_Allies");
			if (alliedFactions.Count() == 1)
			{
				EnqueueFactionBlock(alliesTitle + " - " + GetFactionDisplayName(alliedFactions[0], factionMgr), alliedFactions[0], sorted, playableManager);
			}
			else
			{
				EnqueueHeader(alliesTitle);
				foreach (FactionKey fk : alliedFactions)
				{
					EnqueueFactionBlock(GetFactionDisplayName(fk, factionMgr), fk, sorted, playableManager);
				}
			}
		}

		if (enemyFactions.Count() > 0)
		{
			string enemiesTitle = WidgetManager.Translate("#PS-Uniforms_Enemies");
			if (enemyFactions.Count() == 1)
			{
				EnqueueFactionBlock(enemiesTitle + " - " + GetFactionDisplayName(enemyFactions[0], factionMgr), enemyFactions[0], sorted, playableManager);
			}
			else
			{
				EnqueueHeader(enemiesTitle);
				foreach (FactionKey fk : enemyFactions)
				{
					EnqueueFactionBlock(GetFactionDisplayName(fk, factionMgr), fk, sorted, playableManager);
				}
			}
		}

		StartPendingQueue();
	}

	protected bool IsAlliedFaction(FactionKey targetKey, FactionKey viewerKey, SCR_FactionManager factionMgr, SCR_Faction viewerFaction)
	{
		if (targetKey == viewerKey)
			return true;

		if (PS_AllianceManagerComponent.CanShareMarkersBetween(targetKey, viewerKey))
			return true;

		if (factionMgr && viewerFaction)
		{
			Faction targetFaction = factionMgr.GetFactionByKey(targetKey);
			if (targetFaction && viewerFaction.IsFactionFriendly(targetFaction))
				return true;
		}

		return false;
	}

	protected string GetFactionDisplayName(FactionKey factionKey, SCR_FactionManager factionMgr)
	{
		if (factionMgr)
		{
			Faction f = factionMgr.GetFactionByKey(factionKey);
			if (f && f.GetFactionName() != "")
				return WidgetManager.Translate(f.GetFactionName());
		}
		return factionKey;
	}

	protected ItemPreviewManagerEntity EnsurePreviewManager()
	{
		ChimeraWorld world = ChimeraWorld.CastFrom(GetGame().GetWorld());
		if (!world)
			return null;

		ItemPreviewManagerEntity previewManager = world.GetItemPreviewManager();
		if (previewManager)
			return previewManager;

		Resource rsc = Resource.Load(PREVIEW_MANAGER_PREFAB);
		if (rsc && rsc.IsValid())
		{
			GetGame().SpawnEntityPrefabLocal(rsc, world);
			previewManager = world.GetItemPreviewManager();
		}
		return previewManager;
	}

	protected void AddHeader(string title)
	{
		Widget headerWidget = GetGame().GetWorkspace().CreateWidgets(HEADER_LAYOUT, m_wContentLayout);
		if (!headerWidget)
			return;

		TextWidget text = TextWidget.Cast(headerWidget.FindAnyWidget("HeaderText"));
		if (text)
			text.SetText(title);
	}

	protected void EnqueueHeader(string title)
	{
		if (title.IsEmpty())
			return;

		PS_UniformQueueEntry entry = new PS_UniformQueueEntry();
		entry.m_sHeaderTitle = title;
		m_aPendingQueue.Insert(entry);
	}

	protected void EnqueueFactionBlock(string blockTitle, FactionKey factionKey, notnull array<PS_PlayableContainer> sorted, notnull PS_PlayableManager playableManager)
	{
		array<PS_PlayableContainer> regularSlots = {};
		array<PS_PlayableContainer> reconSlots = {};
		PickRoleSlotsForFaction(factionKey, sorted, playableManager, regularSlots, reconSlots);

		if (regularSlots.Count() > 0)
		{
			EnqueueHeader(blockTitle);
			foreach (PS_PlayableContainer slot : regularSlots)
			{
				PS_UniformQueueEntry entry = new PS_UniformQueueEntry();
				entry.m_Slot = slot;
				m_aPendingQueue.Insert(entry);
			}
		}

		if (reconSlots.Count() > 0)
		{
			EnqueueHeader(blockTitle + " (" + WidgetManager.Translate("#PS-Uniforms_Recon") + ")");
			foreach (PS_PlayableContainer reconSlot : reconSlots)
			{
				PS_UniformQueueEntry reconEntry = new PS_UniformQueueEntry();
				reconEntry.m_Slot = reconSlot;
				m_aPendingQueue.Insert(reconEntry);
			}
		}
	}

	protected void StartPendingQueue()
	{
		if (m_aPendingQueue.IsEmpty())
			return;

		ProcessPendingQueue();
	}

	protected void ProcessPendingQueue()
	{
		if (!m_wContentLayout || !m_CachedPlayableManager)
		{
			CancelPendingQueue();
			return;
		}

		WorkspaceWidget ws = GetGame().GetWorkspace();
		if (!ws)
		{
			CancelPendingQueue();
			return;
		}

		int createdCards = 0;
		while (m_iPendingIndex < m_aPendingQueue.Count() && createdCards < CARDS_PER_FRAME)
		{
			PS_UniformQueueEntry entry = m_aPendingQueue[m_iPendingIndex];
			m_iPendingIndex++;
			if (!entry)
				continue;

			if (!entry.m_sHeaderTitle.IsEmpty())
			{
				AddHeader(entry.m_sHeaderTitle);
				m_wCurrentRow = null;
				m_iCurrentRowCol = 0;
			}
			else if (entry.m_Slot)
			{
				if (m_iCurrentRowCol == 0 || !m_wCurrentRow)
				{
					Widget rowRoot = ws.CreateWidgets(ROW_LAYOUT, m_wContentLayout);
					if (rowRoot)
						m_wCurrentRow = rowRoot.FindAnyWidget("RowLayout");
					else
						m_wCurrentRow = null;
					m_iCurrentRowCol = 0;
				}

				if (m_wCurrentRow)
				{
					CreateCardInRow(m_wCurrentRow, entry.m_Slot, m_CachedPlayableManager, m_CachedPreviewManager);
					createdCards++;
					m_iCurrentRowCol++;
					if (m_iCurrentRowCol >= 2)
						m_iCurrentRowCol = 0;
				}
			}
		}

		if (m_iPendingIndex < m_aPendingQueue.Count())
		{
			if (GetGame() && GetGame().GetCallqueue())
				GetGame().GetCallqueue().CallLater(ProcessPendingQueue, 0, false);
		}
		else
		{
			m_aPendingQueue.Clear();
			m_iPendingIndex = 0;
			m_wCurrentRow = null;
			m_iCurrentRowCol = 0;
		}
	}

	protected void CreateCardInRow(notnull Widget rowWidget, notnull PS_PlayableContainer slot, notnull PS_PlayableManager playableManager, ItemPreviewManagerEntity previewManager)
	{
		Widget card = GetGame().GetWorkspace().CreateWidgets(CARD_LAYOUT, rowWidget);
		if (!card)
			return;

		ResourceName prefabName = playableManager.GetPlayablePrefab(slot.GetRplId());

		FrameWidget previewFrame = FrameWidget.Cast(card.FindAnyWidget("LoadoutPreview"));
		if (previewFrame && previewManager)
		{
			SCR_LoadoutPreviewComponent previewComp = SCR_LoadoutPreviewComponent.Cast(previewFrame.FindHandler(SCR_LoadoutPreviewComponent));
			if (previewComp && previewComp.GetItemPreviewWidget() && prefabName != "")
			{
				ItemPreviewWidget previewWidget = previewComp.GetItemPreviewWidget();
				previewManager.SetPreviewItemFromPrefab(previewWidget, prefabName, null, false, PREVIEW_MAX_LIFETIME_MS);
				previewWidget.SetResolutionScale(1, 1);
				previewWidget.SetVisible(true);
			}
		}

		ImageWidget bgImage = ImageWidget.Cast(card.FindAnyWidget("LoadoutBackgroundImage"));
		if (bgImage)
		{
			SCR_Faction faction = slot.GetFaction();
			if (faction)
				bgImage.SetColor(faction.GetOutlineFactionColor());
		}

		TextWidget label = TextWidget.Cast(card.FindAnyWidget("LoadoutText"));
		if (label)
		{
			string roleName = WidgetManager.Translate(slot.GetName());
			if (roleName == "")
				roleName = WidgetManager.Translate(slot.GetRoleName());
			label.SetText(roleName);
		}
	}

	protected void PickRoleSlotsForFaction(FactionKey factionKey, notnull array<PS_PlayableContainer> sorted, notnull PS_PlayableManager playableManager, out array<PS_PlayableContainer> outRegular, out array<PS_PlayableContainer> outRecon)
	{
		outRegular = {};
		outRecon = {};

		array<string> seenRegularPrefabs = {};
		array<string> seenReconPrefabs = {};

		foreach (PS_PlayableContainer slot : sorted)
		{
			if (!slot || slot.GetFactionKey() != factionKey)
				continue;

			RplId slotId = slot.GetRplId();
			if (playableManager.GetPlayerByPlayable(slotId) == -2)
				continue;

			string rawName = slot.GetName();
			string translated = WidgetManager.Translate(rawName);
			string quad = slot.GetRoleIconQuad();
			string prefab = playableManager.GetPlayablePrefab(slotId);
			if (prefab == "")
				continue;

			string roleText = rawName + " " + translated;
			roleText.ToLower();

			// Exclude assistant/ammo-bearer roles as they visually match riflemen
			if (ContainsAny(roleText, {"assistant", "помощник", "Помощник", "поднос", "Поднос", "ammo bearer", "ammunition"}))
				continue;

			SCR_AIGroup group = playableManager.GetPlayerGroupByPlayable(slotId);
			if (IsReconSlot(group, quad, prefab, roleText))
			{
				if (!seenReconPrefabs.Contains(prefab))
				{
					seenReconPrefabs.Insert(prefab);
					outRecon.Insert(slot);
				}
			}
			else
			{
				if (!seenRegularPrefabs.Contains(prefab))
				{
					seenRegularPrefabs.Insert(prefab);
					outRegular.Insert(slot);
				}
			}
		}
	}

	protected bool IsReconSlot(SCR_AIGroup group, string quad, string prefab, string roleTextLower)
	{
		string groupText = "";
		if (group)
		{
			groupText = PS_GroupHelper.GetGroupName(group) + " " + group.GetCustomName();
			groupText.ToLower();
		}

		string quadLower = quad;
		quadLower.ToLower();

		string prefabLower = prefab;
		prefabLower.ToLower();

		if (ContainsAny(groupText, {"развед", "Развед", "спн", "СпН", "СПН", "спецназ", "Спецназ", "recon", "specops", "special forces", "marsoc", "ranger"}))
			return true;

		// Avoid matching "combat" via substring "bat"
		if (quadLower == "bat" || ContainsAny(quadLower, {"recon", "spn", "specops"}))
			return true;

		if (ContainsAny(prefabLower, {"recon", "_spn", "spn_", "/spn/", "specops", "sso_", "_sso", "gru_"}))
			return true;

		if (!prefabLower.Contains("/regular/") && prefabLower.Contains("marsoc"))
			return true;

		return false;
	}

	protected bool ContainsAny(string text, notnull array<string> needles)
	{
		foreach (string n : needles)
		{
			if (text.Contains(n))
				return true;
		}
		return false;
	}
}
