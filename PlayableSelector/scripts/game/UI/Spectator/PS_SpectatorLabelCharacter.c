[ComponentEditorProps(category: "GameScripted/Character", description: "Add label for observers", color: "0 0 255 255", icon: HYBRID_COMPONENT_ICON)]
class PS_SpectatorLabelCharacterClass : PS_SpectatorLabelClass
{
	
};


class PS_SpectatorLabelCharacter : PS_SpectatorLabel
{
	protected bool m_bDead = false;
	protected bool m_bWounded = false;
	protected SCR_ChimeraCharacter m_eChimeraCharacter;
	protected SCR_CharacterControllerComponent m_ControllerComponent;
	protected PS_PlayableContainer m_cPlayableComponent;
	
	protected ResourceName m_rIconImageSet = "{F3A9B47F55BE8D2B}UI/Textures/Icons/PS_Atlas_x64.imageset";
	
	override void AddToList(IEntity owner)
	{
		super.AddToList(owner);
		
		m_eChimeraCharacter = SCR_ChimeraCharacter.Cast(owner);
		m_cPlayableComponent = PS_PlayableContainer.Cast(m_eChimeraCharacter.FindComponent(PS_PlayableContainer));
		m_ControllerComponent = SCR_CharacterControllerComponent.Cast(m_eChimeraCharacter.FindComponent(SCR_CharacterControllerComponent));
	}

	override ResourceName GetMarkerPrefab()
	{
		return "{7B5E4C2A91D3F608}UI/Spectator/PS_SpectatorMapMarker.layout";
	}
	
	override bool UpdateMarker()
	{
		if (!super.UpdateMarker()) return false;

		bool factionSelected = true;
		if (PS_SpectatorMenu.s_SpectatorMenu)
		{
			PS_AlivePlayerList aliveList = PS_SpectatorMenu.s_SpectatorMenu.GetAlivePlayerList();
			if (aliveList && m_eChimeraCharacter)
			{
				SCR_Faction faction = SCR_Faction.Cast(m_eChimeraCharacter.GetFaction());
				if (faction && !aliveList.IsFactionSelected(faction))
					factionSelected = false;
			}
		}

		if (m_hMapMarkerComponent)
		{
			m_hMapMarkerComponent.SetHiddenByFilter(!factionSelected);

			if (m_ControllerComponent)
			{
				bool isDead = m_ControllerComponent.IsDead();
				m_bDead = isDead;
				m_hMapMarkerComponent.SetDeadState(isDead);

				bool isUnconscious = false;
				if (!isDead)
					isUnconscious = m_ControllerComponent.IsUnconscious();
				m_bWounded = isUnconscious;
				m_hMapMarkerComponent.SetUnconsciousState(isUnconscious);
			}

			return true;
		}

		if (m_wRootMarker)
			m_wRootMarker.SetVisible(factionSelected);

		if (!factionSelected)
			return true;

		if (!m_hManualMarkerComponent || !m_ControllerComponent)
			return true;

		if (!m_bDead)
		{
			if (!m_bWounded && m_ControllerComponent.IsUnconscious()) {
				m_hManualMarkerComponent.SetImage(m_rIconImageSet, "WoundedCharacter");
				m_bWounded = true;
			}
			if (m_bWounded && !m_ControllerComponent.IsUnconscious()) {
				m_hManualMarkerComponent.SetImage(m_rIconImageSet, "Character");
				m_bWounded = false;
			}
			
			if (m_ControllerComponent.IsDead()) {
				m_hManualMarkerComponent.SetImage(m_rIconImageSet, "DeadCharacter");
				m_bDead = true;
			}
		}
		else 
		{
			m_hManualMarkerComponent.SetOpacity(0.4);
		}
		
		return true;
	}
};
