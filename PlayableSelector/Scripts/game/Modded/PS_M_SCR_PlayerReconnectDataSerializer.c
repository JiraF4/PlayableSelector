//! @brief Neutralizes vanilla reconnect character cleanup so PlayableSelector owns slot lifetime across session saves.
modded class SCR_PlayerReconnectDataSerializer : ScriptedStateSerializer
{
	override ESerializeResult Serialize(notnull Managed instance, notnull SaveContext context)
	{
		return ESerializeResult.DEFAULT;
	}

	override bool Deserialize(notnull Managed instance, notnull LoadContext context)
	{
		return true;
	}
}
