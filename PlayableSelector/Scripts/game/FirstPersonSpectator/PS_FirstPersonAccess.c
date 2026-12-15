//! Small project-side helpers the first person spectator needs: who may watch, what a player is
//! controlling, and whether something is still alive. Kept next to the subsystem because every one of
//! these answers a question PlayableSelector stores differently from the lobby the code came from.
class PS_FirstPersonAccess
{
	//------------------------------------------------------------------------------------------------
	//! Is this player allowed to use privileged spectator features (any target, own faction only
	//! ignored, debug panel)? Admins and the Game Master are.
	//! \param[in] playerId player to test, server side
	//! \return true when the player is an admin or holds the editor (Game Master) session
	static bool IsPrivileged(int playerId)
	{
		if (playerId < 0)
			return false;

		if (SCR_Global.IsAdmin(playerId))
			return true;

		return IsGameMaster(playerId);
	}

	//------------------------------------------------------------------------------------------------
	//! Same question for the machine the code is running on.
	//! \return true when the local player is an admin or the Game Master
	static bool IsPrivilegedLocal()
	{
		if (SCR_Global.IsAdmin())
			return true;

		return IsGameMaster(SCR_PlayerController.GetLocalPlayerId());
	}

	//------------------------------------------------------------------------------------------------
	//! Does this player own the currently open editor session? The manager's player ID remains assigned
	//! while the editor is closed, so ownership alone does not mean the player is acting as Game Master.
	//! \param[in] playerId player to test
	//! \return true when the editor session belongs to the player
	static bool IsGameMaster(int playerId)
	{
		SCR_EditorManagerEntity editorManager = SCR_EditorManagerEntity.GetInstance();
		if (!editorManager || !editorManager.IsOpened())
			return false;

		return editorManager.GetPlayerID() == playerId;
	}

	//------------------------------------------------------------------------------------------------
	//! Is the player out of the game - in the spectator? PlayableSelector is body-less: a dead player
	//! either controls nothing at all or still holds their corpse until it is deleted, so both count.
	//! \param[in] playerId player to test, server side
	//! \return true when the player has no living character to play
	static bool IsSpectator(int playerId)
	{
		IEntity controlled = GetGame().GetPlayerManager().GetPlayerControlledEntity(playerId);
		if (!controlled)
			return true;

		return !IsAlive(controlled);
	}

	//------------------------------------------------------------------------------------------------
	//! Is the entity a character that is still in the game?
	//! \param[in] entity entity to test
	//! \return true when it is a character whose damage state is not destroyed
	static bool IsAliveCharacter(IEntity entity)
	{
		if (!SCR_ChimeraCharacter.Cast(entity))
			return false;

		return IsAlive(entity);
	}

	//------------------------------------------------------------------------------------------------
	//! \param[in] entity entity to test
	//! \return true when the entity has a damage manager that has not been destroyed
	static bool IsAlive(IEntity entity)
	{
		SCR_DamageManagerComponent damageManager = SCR_DamageManagerComponent.Cast(entity.FindComponent(SCR_DamageManagerComponent));
		if (!damageManager)
			return true;

		return damageManager.GetState() != EDamageState.DESTROYED;
	}

	//------------------------------------------------------------------------------------------------
	//! \param[in] entity entity to test
	//! \return true when the entity has a damage manager that has been destroyed
	static bool IsDestroyed(IEntity entity)
	{
		return !IsAlive(entity);
	}

	//------------------------------------------------------------------------------------------------
	//! Character replicated under the given id, if this client has it.
	//! \param[in] rplId replication id of the character
	//! \return the character, or null when it is not streamed in or no longer a character
	static SCR_ChimeraCharacter GetCharacterEntity(RplId rplId)
	{
		if (rplId == RplId.Invalid())
			return null;

		// FindItem names the replication component, not the entity it replicates
		RplComponent rpl = RplComponent.Cast(Replication.FindItem(rplId));
		if (!rpl)
			return null;

		return SCR_ChimeraCharacter.Cast(rpl.GetEntity());
	}

	//------------------------------------------------------------------------------------------------
	//! \param[in] value text typed on a chat command line
	//! \return true when the text is a plain non-negative number
	static bool IsNumeric(string value)
	{
		int length = value.Length();
		if (length == 0)
			return false;

		for (int i = 0; i < length; i++)
		{
			string character = value.Get(i);
			if (character < "0" || character > "9")
				return false;
		}

		return true;
	}
}
