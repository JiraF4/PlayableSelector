//! @brief Neutralizes vanilla player controller entity persistence because PlayableSelector restores slot bindings via PS_PlayableManager.
modded class SCR_PlayerControllerSerializer : ScriptedEntitySerializer
{
	override protected ESerializeResult Serialize(notnull IEntity entity, notnull SaveContext context)
	{
		return ESerializeResult.DEFAULT;
	}

	override protected bool Deserialize(notnull IEntity entity, notnull LoadContext context)
	{
		return true;
	}
}
