[ComponentEditorProps(category: "GameScripted/Character", description: "Add label for observers", color: "0 0 255 255", icon: HYBRID_COMPONENT_ICON)]
class PS_SpectatorLabelClass: ScriptComponentClass
{
};


class PS_SpectatorLabel : ScriptComponent
{
	PS_SpectatorLabelsManager m_sSpectatorLabelsManager;
	
	[Attribute(defvalue: "{52CA8FF5F56C6F31}UI/Map/ManualMapMarkerBase.layout", params: "layout")]
	ResourceName m_sMarkerPrefab;
	
	[Attribute()]
	ref PS_ManualMarkerConfig m_cMapMarkerConfig;
	
	[Attribute(defvalue: "{8A4C0D6D625BB09D}UI/Spectator/SpectatorLabelIcon.layout", params: "layout")]
	ResourceName m_sSpectatorLabelLayout;
	
	[Attribute()]
	string m_sBoneName;
	
	protected bool m_bForceShowName;
	
	override void OnPostInit(IEntity owner)
	{
		GetGame().GetCallqueue().CallLater(AddToList, 0, false, owner);
	}
	
	void AddToList(IEntity owner)
	{
		m_sSpectatorLabelsManager = PS_SpectatorLabelsManager.GetInstance();
		if (!m_sSpectatorLabelsManager)
			return;
		m_sSpectatorLabelsManager.RegistrateLabel(this);
		
		if (!m_MapEntity)
			m_MapEntity = SCR_MapEntity.GetMapInstance();
	}
	
	protected Widget m_wRootLabel;
	protected PS_SpectatorLabelIcon m_hLabelIcon;
	protected FrameWidget m_wLabelsFrame;
	void CreateLabel(FrameWidget labelsFrame)
	{
		if (m_wRootLabel) return;
		m_wLabelsFrame = labelsFrame;
		
		m_wRootLabel = GetGame().GetWorkspace().CreateWidgets(m_sSpectatorLabelLayout, m_wLabelsFrame);
		m_hLabelIcon = PS_SpectatorLabelIcon.Cast(m_wRootLabel.FindHandler(PS_SpectatorLabelIcon));
		m_hLabelIcon.SetEntity(GetOwner(), m_sBoneName);
	}
	
	PS_SpectatorLabelIcon GetLabelIcon()
	{
		return m_hLabelIcon;
	}
	
	void UpdateLabel()
	{
		if (!m_wRootLabel) return;
		if (m_MapEntity.IsOpen()) return;
		
		m_hLabelIcon.Update();
	}
	
	void RemoveLabel()
	{
		if (!m_wRootLabel) return;

		PS_SpectatorLabelIconCharacter charIcon = PS_SpectatorLabelIconCharacter.Cast(m_hLabelIcon);
		if (charIcon && PS_SpectatorMenu.s_SpectatorMenu)
			PS_SpectatorMenu.s_SpectatorMenu.ClearStatusTooltip_C(charIcon);

		m_wRootLabel.RemoveFromHierarchy();
		m_wRootLabel = null;
		m_hLabelIcon = null;
	}
	
	protected Widget m_wRootMarker;
	protected SCR_MapEntity m_MapEntity;
	protected FrameWidget m_wMapFrame;
	protected PS_ManualMarkerComponent m_hManualMarkerComponent;
	protected PS_SpectatorMapMarkerComponent m_hMapMarkerComponent;

	ResourceName GetMarkerPrefab()
	{
		return m_sMarkerPrefab;
	}

	bool UpdateMarker()
	{
		if (!m_cMapMarkerConfig) return false;
		if (!m_MapEntity || !m_MapEntity.IsOpen()) return false;
		if (!m_wRootMarker) CreateMarker();
		if (!m_wRootMarker) return false;

		bool hiddenByFactionLock = false;
		PS_GameModeCoop gameModeCoop = PS_GameModeCoop.Cast(GetGame().GetGameMode());
		if (gameModeCoop && gameModeCoop.GetSpectatorFactionLock())
		{
			SCR_ChimeraCharacter chimeraCharacter = SCR_ChimeraCharacter.Cast(GetOwner());
			PS_PlayableManager playableManager = PS_PlayableManager.GetInstance();
			PlayerController playerController = GetGame().GetPlayerController();
			if (chimeraCharacter && playableManager && playerController)
			{
				if (chimeraCharacter.GetFactionKey() != playableManager.GetPlayerFactionKeyRemembered(playerController.GetPlayerId()))
					hiddenByFactionLock = true;
			}
		}

		if (m_hMapMarkerComponent)
		{
			m_hMapMarkerComponent.SetHiddenByFactionLock(hiddenByFactionLock);
			m_hMapMarkerComponent.SetEntitySize(m_cMapMarkerConfig.m_fWorldSize);

			vector origin = GetOwner().GetOrigin();
			vector yawPitchRoll = GetOwner().GetYawPitchRoll();
			m_hMapMarkerComponent.ProjectPose(origin[0], origin[2], yawPitchRoll[0]);

			return true;
		}

		if (!m_hManualMarkerComponent) return false;

		if (hiddenByFactionLock)
			m_hManualMarkerComponent.SetOpacity(0);
		else
			m_hManualMarkerComponent.SetOpacity(1);

		m_hManualMarkerComponent.SetSlotWorld(GetOwner().GetOrigin()
			, GetOwner().GetYawPitchRoll() + Vector(90, 0, 0), m_cMapMarkerConfig.m_fWorldSize
			, m_cMapMarkerConfig.m_bUseWorldScale, m_cMapMarkerConfig.m_fMinSize);

		return true;
	}
	
	void CreateMarker()
	{
		// Get map frame
		Widget mapFrame = m_MapEntity.GetMapMenuRoot().FindAnyWidget(SCR_MapConstants.MAP_FRAME_NAME);
		if (!mapFrame) mapFrame = m_MapEntity.GetMapMenuRoot();
		if (!mapFrame) return; // Somethig gone wrong
		
		// Create and init marker
		m_wRootMarker = GetGame().GetWorkspace().CreateWidgets(GetMarkerPrefab(), mapFrame);
		if (!m_wRootMarker) return;

		m_hMapMarkerComponent = PS_SpectatorMapMarkerComponent.Cast(m_wRootMarker.FindHandler(PS_SpectatorMapMarkerComponent));
		if (m_hMapMarkerComponent)
		{
			m_hMapMarkerComponent.SetEntitySize(m_cMapMarkerConfig.m_fWorldSize);

			SCR_ChimeraCharacter mapMarkerCharacter = SCR_ChimeraCharacter.Cast(GetOwner());
			if (mapMarkerCharacter)
			{
				SCR_Faction mapMarkerFaction = SCR_Faction.Cast(mapMarkerCharacter.GetFaction());
				if (mapMarkerFaction)
					m_hMapMarkerComponent.SetMarkerColor(mapMarkerFaction.GetOutlineFactionColor());
			}
			return;
		}

		m_hManualMarkerComponent = PS_ManualMarkerComponent.Cast(m_wRootMarker.FindHandler(PS_ManualMarkerComponent));
		if (!m_hManualMarkerComponent) return;
		m_hManualMarkerComponent.SetImage(m_cMapMarkerConfig.m_sImageSet, m_cMapMarkerConfig.m_sQuadName);
		m_hManualMarkerComponent.SetImageGlow(m_cMapMarkerConfig.m_sImageSetGlow, m_cMapMarkerConfig.m_sQuadName);
		m_hManualMarkerComponent.SetDescription(m_cMapMarkerConfig.m_sDescription);
		m_hManualMarkerComponent.SetColor(m_cMapMarkerConfig.m_MarkerColor);
		m_hManualMarkerComponent.OnMouseLeave(null, null, 0, 0);
		
		SCR_ChimeraCharacter chimeraCharacter = SCR_ChimeraCharacter.Cast(GetOwner());
		if (!chimeraCharacter)
			return;
		
		SCR_Faction faction = SCR_Faction.Cast(chimeraCharacter.GetFaction());
		if (faction)
			m_hManualMarkerComponent.SetColor(faction.GetOutlineFactionColor());
	}
	
	void RemoveMarker()
	{
		if (!m_wRootMarker) return;

		m_wRootMarker.RemoveFromHierarchy();
		m_wRootMarker = null;
		m_hManualMarkerComponent = null;
		m_hMapMarkerComponent = null;
	}
	
	void PS_SpectatorLabel(IEntityComponentSource src, IEntity ent, IEntity parent)
	{
		
	}
	
	void ~PS_SpectatorLabel()
	{
		if (m_sSpectatorLabelsManager)
			m_sSpectatorLabelsManager.UnRegistrateLabel(this);
		
		RemoveLabel();
		RemoveMarker();
	}
}
