// What the spectator body reads to show the same wounded body parts as the real character, see PS_FirstPersonBodyMeshes
modded class SCR_CharacterHitZone
{
    bool PS_IsWounded()
    {
        return m_bIsWounded;
    }

    // body part names, as CharacterIdentityComponent.SetWoundState takes them
    array<string> PS_GetDamageSubmeshes()
    {
        return m_aDamageSubmeshes;
    }
}
