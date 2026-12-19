// Displays 3D character uniform previews for allied and enemy factions (Commander, Machinegunner, Rifleman, Sniper).

class PS_MissionDescriptionUniformsUI : PS_MissionDescriptionContentUI
{
	protected static const ResourceName CARD_LAYOUT = "{A8D4102F5C7E9B11}UI/MissionDescription/UniformCard.layout";
	protected static const ResourceName HEADER_LAYOUT = "{A8D4102F5C7E9B12}UI/MissionDescription/UniformSectionHeader.layout";
	protected static const ResourceName ROW_LAYOUT = "{A8D4102F5C7E9B13}UI/MissionDescription/UniformRow.layout";
	protected static const ResourceName PREVIEW_MANAGER_PREFAB = "{9F18C476AB860F3B}Prefabs/World/Game/ItemPreviewManager.et";

	protected VerticalLayoutWidget m_wContentLayout;

	override void HandlerAttached(Widget w)
	{
		super.HandlerAttached(w);
		m_wContentLayout = VerticalLayoutWidget.Cast(w.FindAnyWidget("ContentLayout"));
	}

	override void SetMissionDescription(PS_MissionDescription description)
	{
		super.SetMissionDescription(description);
		PopulateUniforms();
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

		ItemPreviewManagerEntity previewManager = EnsurePreviewManager();

		if (viewerFactionKey == "")
		{
			foreach (FactionKey fk : alliedFactions)
			{
				AddFactionBlock(GetFactionDisplayName(fk, factionMgr), fk, sorted, playableManager, previewManager);
			}
			return;
		}

		if (alliedFactions.Count() > 0)
		{
			string alliesTitle = WidgetManager.Translate("#PS-Uniforms_Allies");
			if (alliedFactions.Count() == 1)
			{
				AddFactionBlock(alliesTitle + " - " + GetFactionDisplayName(alliedFactions[0], factionMgr), alliedFactions[0], sorted, playableManager, previewManager);
			}
			else
			{
				AddHeader(alliesTitle);
				foreach (FactionKey fk : alliedFactions)
				{
					AddFactionBlock(GetFactionDisplayName(fk, factionMgr), fk, sorted, playableManager, previewManager);
				}
			}
		}

		if (enemyFactions.Count() > 0)
		{
			string enemiesTitle = WidgetManager.Translate("#PS-Uniforms_Enemies");
			if (enemyFactions.Count() == 1)
			{
				AddFactionBlock(enemiesTitle + " - " + GetFactionDisplayName(enemyFactions[0], factionMgr), enemyFactions[0], sorted, playableManager, previewManager);
			}
			else
			{
				AddHeader(enemiesTitle);
				foreach (FactionKey fk : enemyFactions)
				{
					AddFactionBlock(GetFactionDisplayName(fk, factionMgr), fk, sorted, playableManager, previewManager);
				}
			}
		}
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

	protected void AddFactionBlock(string blockTitle, FactionKey factionKey, notnull array<PS_PlayableContainer> sorted, notnull PS_PlayableManager playableManager, ItemPreviewManagerEntity previewManager)
	{
		array<PS_PlayableContainer> regularSlots = {};
		array<PS_PlayableContainer> reconSlots = {};
		PickRoleSlotsForFaction(factionKey, sorted, playableManager, regularSlots, reconSlots);

		if (regularSlots.Count() > 0)
		{
			AddHeader(blockTitle);
			AddSlotGrid(regularSlots, playableManager, previewManager);
		}

		if (reconSlots.Count() > 0)
		{
			AddHeader(blockTitle + " (" + WidgetManager.Translate("#PS-Uniforms_Recon") + ")");
			AddSlotGrid(reconSlots, playableManager, previewManager);
		}
	}

	protected void AddSlotGrid(notnull array<PS_PlayableContainer> slots, notnull PS_PlayableManager playableManager, ItemPreviewManagerEntity previewManager)
	{
		Widget currentRow = null;
		int col = 0;

		foreach (PS_PlayableContainer slot : slots)
		{
			if (col == 0)
			{
				Widget rowRoot = GetGame().GetWorkspace().CreateWidgets(ROW_LAYOUT, m_wContentLayout);
				if (rowRoot)
					currentRow = rowRoot.FindAnyWidget("RowLayout");
				else
					currentRow = null;
			}

			if (!currentRow)
				continue;

			CreateCardInRow(currentRow, slot, playableManager, previewManager);
			col++;
			if (col >= 2)
				col = 0;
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
				previewManager.SetPreviewItemFromPrefab(previewWidget, prefabName);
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

		if (ContainsAny(prefabLower, {"recon", "_spn", "spn_", "specops", "marsoc", "sso_", "_sso", "gru_"}))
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
