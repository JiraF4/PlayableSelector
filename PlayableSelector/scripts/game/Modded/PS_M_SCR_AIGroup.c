modded class SCR_AIGroup : ChimeraAIGroup
{
	protected bool m_bPSResumeSpawnSuppressed;

	[Attribute("", UIWidgets.EditBox, "Custom name", category: "Reforger Lobby")]
	string m_sCustomNameSet;
	
	[Attribute("", UIWidgets.CheckBox, "Set all characters playable", category: "Reforger Lobby")]
	bool m_bSetPlayable;
	
	[Attribute("", UIWidgets.Auto, "", category: "Reforger Lobby")]
	vector m_vRespawnPosition;

	[Attribute("undefined", UIWidgets.EditBox, "Quad (sprite) name for the squad spawn marker.", category: "Reforger Lobby")]
	string m_sQuadName;

	[Attribute("", UIWidgets.ResourceNamePicker, "Imageset for the squad spawn marker.", category: "Reforger Lobby")]
	ResourceName m_sImageSet;

	[Attribute("", UIWidgets.ResourceNamePicker, "Glow imageset for the squad spawn marker.", category: "Reforger Lobby")]
	ResourceName m_sImageSetGlow;

	string GetSquadMarkerQuad()
	{
		if (m_sQuadName == "")
			return "undefined";
		return m_sQuadName;
	}

	ResourceName GetSquadMarkerImageSet()
	{
		return m_sImageSet;
	}

	ResourceName GetSquadMarkerImageSetGlow()
	{
		return m_sImageSetGlow;
	}

	override void EOnInit(IEntity owner)
	{
		// WHY ther's no way to set it in group directly without this stupid injection?
		if (m_iNameAuthorID == 0)
		{
			m_sCustomName = m_sCustomNameSet;
			m_iNameAuthorID = -1;
		}
		
		if (m_bSetPlayable)
			Event_OnInit.Insert(MakePlayable);

		if (PS_ShouldSuppressMemberSpawning())
		{
			IgnoreSpawning(true);
			SetDeleteWhenEmpty(false);
		}
		
		super.EOnInit(owner);
	}

	override bool ExpandOneMember()
	{
		if (PS_ShouldSuppressMemberSpawning())
		{
			SetDeleteWhenEmpty(false);
			InvokeEventOnInit();
			return false;
		}

		return super.ExpandOneMember();
	}

	override bool IsExpandComplete()
	{
		if (PS_ShouldSuppressMemberSpawning())
		{
			SetDeleteWhenEmpty(false);
			InvokeEventOnInit();
			return true;
		}

		return super.IsExpandComplete();
	}

	//! @brief Suppresses initial and queued AI member spawning while a session snapshot is being applied.
	protected bool PS_ShouldSuppressMemberSpawning()
	{
		if (m_bPSResumeSpawnSuppressed)
			return true;
		if (GetWorld().IsEditMode())
			return false;

		PersistenceSystem persistence = PersistenceSystem.GetInstance();
		string kind = "map squad";
		if (!IsLoaded())
		{
			if (!persistence || !persistence.WasDataLoaded() || persistence.GetState() >= EPersistenceSystemState.ACTIVE)
				return false;

			kind = "restored group";
		}
		else if (!persistence || !persistence.WasDataLoaded())
		{
			SaveGameManager manager = GetGame().GetSaveGameManager();
			if (!manager || !manager.GetActiveSave())
				return false;
			if (persistence && persistence.GetState() >= EPersistenceSystemState.ACTIVE)
				return false;
		}

		m_bPSResumeSpawnSuppressed = true;
		if (Replication.IsServer())
			Print(string.Format("[PS_Lobby] Resume: member spawning suppressed for %1 '%2'", kind, GetName()), LogLevel.NORMAL);
		return true;
	}
	
	void MakePlayable(SCR_AIGroup group)
	{
		array<AIAgent> outAgents = new array<AIAgent>();
		GetAgents(outAgents);
		foreach (AIAgent agent : outAgents)
		{
			IEntity entity = agent.GetControlledEntity();
			PS_PlayableComponent playableComponent = PS_PlayableComponent.Cast(entity.FindComponent(PS_PlayableComponent));
			if (playableComponent)
				playableComponent.SetPlayable(true);
		}
	}
	
	void SetPlayable(bool playable)
	{
		m_bPlayable = playable;
	}
	
	override string GetCustomName()
	{
		// THERE IS NO WAY TO MAKE GROUP NAME FROM SERVER
		// WHY? THIS IS STUPID...
		
		if (GetGame().GetPlayerController())
		{
			SocialComponent socialComp = SocialComponent.Cast(GetGame().GetPlayerController().FindComponent(SocialComponent));
			if (RplSession.Mode() != RplMode.Dedicated)
				if (!socialComp.IsRestricted(m_iNameAuthorID, EUserInteraction.UserGeneratedContent) && m_iNameAuthorID != -1 /* -1 is server "player" since 0 = invalide*/)
					return string.Empty;
		}
		
		return m_sCustomName;
	}
	
	int GetCallsignNum()
	{
		SCR_CallsignGroupComponent callsignComponent = SCR_CallsignGroupComponent.Cast(FindComponent(SCR_CallsignGroupComponent));
		if (!callsignComponent)
			return 0;
		int company, platoon, squad;
		callsignComponent.GetCallsignIndexes(company, platoon, squad);
		return 1000000 * company + 1000 * platoon + 1 * squad;
	}
}