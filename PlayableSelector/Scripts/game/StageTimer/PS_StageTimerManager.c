[ComponentEditorProps(category: "GameScripted/GameMode/Components", description: "Автотаймер переключения стадий лобби")]
class PS_StageTimerManagerClass : SCR_BaseGameModeComponentClass
{
};

/**
 * @brief Серверный компонент автоматического переключения стадий подготовки.
 * @note На этапе GAME и при отключённой опции m_bStageTimerEnabled неактивен; не конфликтует с PS_FreezeManager и QuickTvT.
 */
class PS_StageTimerManager : SCR_BaseGameModeComponent
{
	[RplProp()]
	protected bool m_bEnabled;

	[RplProp()]
	protected bool m_bElapsedEnabled;

	[RplProp()]
	protected bool m_bStageStarted;

	[RplProp()]
	protected bool m_bExternallyManaged;

	[RplProp()]
	protected bool m_bActive;

	[RplProp()]
	protected bool m_bPaused;

	[RplProp()]
	protected bool m_bWaitingPlayers;

	// Серверная метка начала текущей стадии в секундах (WorldTimestamp.DiffSeconds(zero)).
	[RplProp()]
	protected float m_fStageStartedServerSec;

	// Серверная метка окончания текущей стадии в секундах (WorldTimestamp.DiffSeconds(zero)).
	[RplProp()]
	protected float m_fStageEndServerSec;

	[RplProp()]
	protected float m_fPausedRemainingSec;

	protected PS_GameModeCoop m_GameModeCoop;
	protected bool m_bNotifyEnabled;
	protected bool m_bNotifiedForStage;
	protected static PS_StageTimerManager s_Instance;

	//------------------------------------------------------------------------------------------------
	static PS_StageTimerManager GetInstance()
	{
		return s_Instance;
	}

	//------------------------------------------------------------------------------------------------
	static float GetServerTimeSeconds()
	{
		ChimeraWorld world = GetGame().GetWorld();
		if (!world)
			return 0.0;

		WorldTimestamp zero;
		return world.GetServerTimestamp().DiffSeconds(zero);
	}

	//------------------------------------------------------------------------------------------------
	bool IsTimerEnabled()
	{
		return m_bEnabled;
	}

	//------------------------------------------------------------------------------------------------
	bool IsExternallyManaged()
	{
		return m_bExternallyManaged;
	}

	//------------------------------------------------------------------------------------------------
	bool IsTimerActive()
	{
		return m_bActive;
	}

	//------------------------------------------------------------------------------------------------
	bool HasStageStarted()
	{
		return !m_bExternallyManaged && m_bElapsedEnabled && m_bStageStarted;
	}

	//------------------------------------------------------------------------------------------------
	float GetElapsedSeconds()
	{
		if (m_bExternallyManaged || !m_bElapsedEnabled || !m_bStageStarted)
			return 0.0;

		return Math.Max(0.0, GetServerTimeSeconds() - m_fStageStartedServerSec);
	}

	//------------------------------------------------------------------------------------------------
	bool IsPaused()
	{
		return m_bPaused;
	}

	//------------------------------------------------------------------------------------------------
	bool IsWaitingPlayers()
	{
		return m_bWaitingPlayers;
	}

	//------------------------------------------------------------------------------------------------
	float GetRemainingSeconds()
	{
		if (!m_bEnabled || !m_bActive)
			return 0.0;

		if (m_bPaused || m_bWaitingPlayers)
			return Math.Max(0.0, m_fPausedRemainingSec);

		return Math.Max(0.0, m_fStageEndServerSec - GetServerTimeSeconds());
	}

	//------------------------------------------------------------------------------------------------
	override void OnPostInit(IEntity owner)
	{
		super.OnPostInit(owner);

		s_Instance = this;
		m_GameModeCoop = PS_GameModeCoop.Cast(owner);
	}

	//------------------------------------------------------------------------------------------------
	override void OnDelete(IEntity owner)
	{
		if (GetGame() && GetGame().GetCallqueue())
			GetGame().GetCallqueue().Remove(Tick_S);
		m_bNotifiedForStage = false;

		if (s_Instance == this)
			s_Instance = null;

		super.OnDelete(owner);
	}

	//------------------------------------------------------------------------------------------------
	void Initialize_S(PS_GameModeCoop gameMode)
	{
		if (!Replication.IsServer() || !gameMode)
			return;

		m_GameModeCoop = gameMode;
		m_bExternallyManaged = gameMode.IsStageTimerManagedExternally();
		m_bEnabled = gameMode.IsStageTimerEnabled();
		m_bElapsedEnabled = gameMode.IsStageElapsedTimerEnabled();
		m_bNotifyEnabled = gameMode.IsStageTimerNotificationsEnabled();

		OnGameStateChanged_S(gameMode.GetState());
	}

	//------------------------------------------------------------------------------------------------
	void OnGameStateChanged_S(SCR_EGameModeState newState)
	{
		if (!Replication.IsServer() || !m_GameModeCoop)
			return;

		GetGame().GetCallqueue().Remove(Tick_S);
		m_bNotifiedForStage = false;

		if (m_bExternallyManaged)
		{
			m_bStageStarted = false;
			m_fStageStartedServerSec = 0.0;
			ResetState_S();
			return;
		}

		m_bStageStarted = true;
		m_fStageStartedServerSec = GetServerTimeSeconds();

		if (!m_bEnabled || !IsTimedState(newState))
		{
			ResetState_S();
			return;
		}

		int durationMs = m_GameModeCoop.GetStageTimerDurationMs(newState);
		if (durationMs <= 0)
		{
			ResetState_S();
			return;
		}

		float durationSec = durationMs * 0.001;
		m_bActive = true;
		m_bPaused = false;

		int minPlayers = m_GameModeCoop.GetStageMinPlayers();
		int playerCount = GetConnectedPlayerCount();

		if (newState == SCR_EGameModeState.PREGAME && minPlayers > 0 && playerCount < minPlayers)
		{
			m_bWaitingPlayers = true;
			m_fPausedRemainingSec = durationSec;
			m_fStageEndServerSec = 0.0;
		}
		else
		{
			m_bWaitingPlayers = false;
			m_fPausedRemainingSec = 0.0;
			m_fStageEndServerSec = GetServerTimeSeconds() + durationSec;
		}

		Replication.BumpMe();
		GetGame().GetCallqueue().CallLater(Tick_S, 1000, true);
	}

	//------------------------------------------------------------------------------------------------
	void Pause_S()
	{
		if (!Replication.IsServer() || !m_bEnabled || !m_bActive || m_bPaused)
			return;

		m_fPausedRemainingSec = GetRemainingSeconds();
		m_fStageEndServerSec = 0.0;
		m_bPaused = true;

		GetGame().GetCallqueue().Remove(Tick_S);
		m_bNotifiedForStage = false;
		Replication.BumpMe();
	}

	//------------------------------------------------------------------------------------------------
	void Start_S()
	{
		if (!Replication.IsServer() || !m_bEnabled || !m_bActive)
			return;

		if (!m_bPaused && !m_bWaitingPlayers)
			return;

		float remaining = Math.Max(1.0, m_fPausedRemainingSec);
		m_bPaused = false;
		m_bWaitingPlayers = false;
		m_fPausedRemainingSec = 0.0;
		m_fStageEndServerSec = GetServerTimeSeconds() + remaining;

		GetGame().GetCallqueue().Remove(Tick_S);
		m_bNotifiedForStage = false;
		GetGame().GetCallqueue().CallLater(Tick_S, 1000, true);
		Replication.BumpMe();
	}

	//------------------------------------------------------------------------------------------------
	void AdjustTimer_S(int seconds, bool isRelative)
	{
		if (!Replication.IsServer() || !m_bEnabled || !m_GameModeCoop)
			return;

		SCR_EGameModeState state = m_GameModeCoop.GetState();
		if (!IsTimedState(state))
			return;

		if (!m_bActive)
		{
			if (isRelative || seconds <= 0)
				return;

			m_bActive = true;
			m_bPaused = false;
			m_bWaitingPlayers = false;
			m_fPausedRemainingSec = 0.0;
			m_fStageEndServerSec = GetServerTimeSeconds() + Math.Clamp(seconds, 1, 86400);

			GetGame().GetCallqueue().Remove(Tick_S);
		m_bNotifiedForStage = false;
			GetGame().GetCallqueue().CallLater(Tick_S, 1000, true);
			Replication.BumpMe();
			return;
		}

		float current = GetRemainingSeconds();
		float nextVal;
		if (isRelative)
			nextVal = Math.Clamp(current + seconds, 1.0, 86400.0);
		else
			nextVal = Math.Clamp(seconds, 1.0, 86400.0);

		if (m_bPaused || m_bWaitingPlayers)
			m_fPausedRemainingSec = nextVal;
		else
			m_fStageEndServerSec = GetServerTimeSeconds() + nextVal;

		if (nextVal > 3.0)
			m_bNotifiedForStage = false;

		Replication.BumpMe();
	}

	//------------------------------------------------------------------------------------------------
	protected void Tick_S()
	{
		if (!Replication.IsServer() || !m_GameModeCoop || !m_bEnabled || !m_bActive)
		{
			GetGame().GetCallqueue().Remove(Tick_S);
		m_bNotifiedForStage = false;
			return;
		}

		if (m_bPaused)
			return;

		if (m_bWaitingPlayers)
		{
			if (m_GameModeCoop.GetState() != SCR_EGameModeState.PREGAME || GetConnectedPlayerCount() >= m_GameModeCoop.GetStageMinPlayers())
			{
				m_bWaitingPlayers = false;
				m_fStageEndServerSec = GetServerTimeSeconds() + m_fPausedRemainingSec;
				m_fPausedRemainingSec = 0.0;
				Replication.BumpMe();
			}
			return;
		}

		float remaining = GetRemainingSeconds();
		if (m_bNotifyEnabled && !m_bNotifiedForStage && remaining > 0.0 && remaining <= 3.0)
		{
			m_bNotifiedForStage = true;
			string msg = GetPreTransitionMessage_S(m_GameModeCoop.GetState());
			if (!msg.IsEmpty())
				SendSystemMessage_S(msg);
		}

		if (remaining <= 0.0)
		{
			SCR_EGameModeState currentState = m_GameModeCoop.GetState();
			GetGame().GetCallqueue().Remove(Tick_S);
		m_bNotifiedForStage = false;
			ResetState_S();
			m_GameModeCoop.AdvanceGameState(currentState);
		}
	}

	//------------------------------------------------------------------------------------------------
	protected void ResetState_S()
	{
		m_bActive = false;
		m_bPaused = false;
		m_bWaitingPlayers = false;
		m_fStageEndServerSec = 0.0;
		m_fPausedRemainingSec = 0.0;
		Replication.BumpMe();
	}

	//! @brief Restores stage timer state after session resume (e.g. QuickTvT GAME countdown).
	void RestoreState_S(bool active, bool paused, float remainingSec, float elapsedSec)
	{
		if (!Replication.IsServer())
			return;

		GetGame().GetCallqueue().Remove(Tick_S);
		m_bNotifiedForStage = false;

		if (!m_bEnabled || !active)
		{
			ResetState_S();
			return;
		}

		m_bActive = true;
		m_bPaused = paused;
		m_bWaitingPlayers = false;
		m_bStageStarted = true;
		m_fStageStartedServerSec = GetServerTimeSeconds() - Math.Max(0.0, elapsedSec);

		float clampedRem = Math.Max(0.0, remainingSec);
		if (m_bPaused)
		{
			m_fPausedRemainingSec = clampedRem;
			m_fStageEndServerSec = 0.0;
		}
		else
		{
			m_fPausedRemainingSec = 0.0;
			m_fStageEndServerSec = GetServerTimeSeconds() + clampedRem;
			GetGame().GetCallqueue().CallLater(Tick_S, 1000, true);
		}

		Replication.BumpMe();
	}

	//------------------------------------------------------------------------------------------------
	protected bool IsTimedState(SCR_EGameModeState state)
	{
		return state == SCR_EGameModeState.PREGAME
			|| state == SCR_EGameModeState.SLOTSELECTION
			|| state == SCR_EGameModeState.BRIEFING
			|| state == SCR_EGameModeState.DEBRIEFING;
	}

	//------------------------------------------------------------------------------------------------
	protected int GetConnectedPlayerCount()
	{
		PlayerManager pm = GetGame().GetPlayerManager();
		if (!pm)
			return 0;

		return pm.GetPlayerCount();
	}

	//------------------------------------------------------------------------------------------------
	protected string GetPreTransitionMessage_S(SCR_EGameModeState currentState)
	{
		switch (currentState)
		{
			case SCR_EGameModeState.PREGAME:
				return "#PS-StageTimer_Slotting";
			case SCR_EGameModeState.SLOTSELECTION:
				return "#PS-StageTimer_Briefing";
			case SCR_EGameModeState.BRIEFING:
				return "#PS-StageTimer_Game";
		}
		return "";
	}

	//------------------------------------------------------------------------------------------------
	protected void SendSystemMessage_S(string message)
	{
		if (!Replication.IsServer() || message.IsEmpty())
			return;

		SCR_ChatPanelManager chatPanelManager = SCR_ChatPanelManager.GetInstance();
		if (!chatPanelManager)
			return;

		ChatCommandInvoker invoker = chatPanelManager.GetCommandInvoker("smsg");
		if (invoker)
			invoker.Invoke(null, message);
	}
}
