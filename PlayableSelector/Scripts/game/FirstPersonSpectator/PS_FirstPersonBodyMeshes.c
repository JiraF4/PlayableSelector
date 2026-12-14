/*
    Skin under clothing. Loadout slots hide body submeshes and wounds swap them, while a body part gets the
    bare mesh with every submesh on. There is no getter for submesh visibility, so the watcher works it out
    from IsCovered and the hit zones' wound flags. The part to submesh names are those of vanilla's
    Configs/Identities/BaseBodyMeshConfig.conf, which script cannot read.
*/
class PS_FirstPersonBodyMeshes
{
    static const int CHECK_MS = 200;

    // PartType, HealthyVersion, WoundVersion
    protected static const ref array<string> PARTS = {
        "Arm_L",        "Basebody_Arm_L",       "Basebody_Arm_L_wound",
        "Arm_R",        "Basebody_Arm_R",       "Basebody_Arm_R_wound",
        "ArmUpper_L",   "Basebody_ArmUpper_L",  "Basebody_ArmUpper_L_wound",
        "ArmUpper_R",   "Basebody_ArmUpper_R",  "Basebody_ArmUpper_R_wound",
        "Calf_L",       "Basebody_Calf_L",      "Basebody_Calf_L_wound",
        "Calf_R",       "Basebody_Calf_R",      "Basebody_Calf_R_wound",
        "Foot_L",       "Basebody_Foot_L",      "Basebody_Foot_L_wound",
        "Foot_R",       "Basebody_Foot_R",      "Basebody_Foot_R_wound",
        "Groin",        "Basebody_Groin",       "Basebody_Groin_wound",
        "Hand_L",       "Basebody_Hand_L",      "Basebody_Hand_L_wound",
        "Hand_R",       "Basebody_Hand_R",      "Basebody_Hand_R_wound",
        "Leg_L",        "Basebody_Leg_L",       "Basebody_Leg_L_wound",
        "Leg_R",        "Basebody_Leg_R",       "Basebody_Leg_R_wound",
        "Torso",        "Basebody_Torso",       "Basebody_Torso_wound",
        "Head",         "Head",                 "Head_wound",
        "CalfLower_L",  "Basebody_CalfLower_L", "Basebody_CalfLower_L_wound",
        "CalfLower_R",  "Basebody_CalfLower_R", "Basebody_CalfLower_R_wound",
        "Head_neck",    "Head_neck",            "Head_wound_neck"
    };

    /*
        Per part, the submesh indices on a body part: healthy and wounded, -1 where the mesh lacks one.
        Empty when it has none of them - not a body. shown is the state last set, -1 for not set yet.
    */
    static void Find(notnull IEntity part, notnull array<int> indices, notnull array<int> shown)
    {
        indices.Clear();
        shown.Clear();

        bool hasAny;
        for (int i = 0; i < PARTS.Count(); i += 3)
        {
            int healthy = GameAnimationUtils.FindMeshIndex(part, PARTS[i + 1]);
            int wounded = GameAnimationUtils.FindMeshIndex(part, PARTS[i + 2]);
            indices.Insert(healthy);
            indices.Insert(wounded);
            shown.Insert(-1);
            shown.Insert(-1);
            if (healthy >= 0 || wounded >= 0)
                hasAny = true;
        }

        if (!hasAny)
        {
            indices.Clear();
            shown.Clear();
        }
    }

    /*
        Per part of the real character, two flags: shown healthy, shown wounded. False for both when covered.
        False if the character has no identity to say what is covered.
    */
    static bool Read(notnull ChimeraCharacter character, notnull array<bool> visible)
    {
        visible.Clear();

        CharacterIdentityComponent identity = CharacterIdentityComponent.Cast(character.FindComponent(CharacterIdentityComponent));
        if (!identity)
            return false;

        array<string> woundedParts = {};
        SCR_DamageManagerComponent damageManager = character.GetDamageManager();
        if (damageManager)
        {
            array<HitZone> hitZones = {};
            damageManager.GetAllHitZones(hitZones);
            foreach (HitZone hitZone : hitZones)
            {
                SCR_CharacterHitZone characterHitZone = SCR_CharacterHitZone.Cast(hitZone);
                if (!characterHitZone || !characterHitZone.PS_IsWounded())
                    continue;

                array<string> submeshes = characterHitZone.PS_GetDamageSubmeshes();
                if (submeshes)
                    woundedParts.InsertAll(submeshes);
            }
        }

        for (int i = 0; i < PARTS.Count(); i += 3)
        {
            bool isUncovered = !identity.IsCovered(PARTS[i]);
            bool isWounded = woundedParts.Contains(PARTS[i]);
            visible.Insert(isUncovered && !isWounded);
            visible.Insert(isUncovered && isWounded);
        }

        return true;
    }

    // sets only what changed since the last call for this part
    static void Apply(notnull IEntity part, notnull array<int> indices, notnull array<int> shown, notnull array<bool> visible)
    {
        if (indices.Count() != visible.Count() || shown.Count() != visible.Count())
            return;

        foreach (int i, int meshIndex : indices)
        {
            if (meshIndex < 0)
                continue;

            int state = 0;
            if (visible[i])
                state = 1;

            if (shown[i] == state)
                continue;

            GameAnimationUtils.ShowMesh(part, meshIndex, visible[i]);
            shown[i] = state;
        }
    }
}
