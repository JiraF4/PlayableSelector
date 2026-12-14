/*
    The engine only answers "is context X active", never "which context is active", so the current one is
    found by probing a known list from the most specific entry down to the most generic.
*/
class PS_FirstPersonContextProbe
{
    static ref array<string> s_aContexts = {
        // PlayableSelector menus, most specific first
        "PlayableRespawnMenuContext",
        "FadeToGameContext",
        "CutsceneMenuContext",
        "DebriefingMenuContext",
        "BriefingMapContext",
        "PreviewMapContext",
        "LobbyContext",
        "SpectatorContext",
        "InitStateMenuContext",
        "SlottingStateMenuContext",
        "BriefingStateMenuContext",
        "AfterActionReportStateMenuContext",
        "ShapeShooterMenuContext",
        "StackdriftMenuContext",
        // vanilla menus / overlays
        "MenuTextEditContext",
        "DeployMenuContext",
        "PlayerMenuContext",
        "GroupMenuContext",
        "TaskAssignGroupListContext",
        "TaskListMapContext",
        "TaskListContext",
        "InventoryContext",
        "MapContext",
        "ChatContext",
        "RadialMenuLeftContext",
        "RadialMenuRightContext",
        "RadialMenuContext",
        "VONMenuOpeningContext",
        "VONContext",
        "EditorContext",
        "MenuContext",
        // vanilla cameras
        "ScriptCameraFreeFlyContext",
        "ScriptCameraContext",
        // vanilla vehicles
        "TurretOpticsContext",
        "TurretWeaponAimContext",
        "TurretWeaponContext",
        "TurretMovementContext",
        "TurretContext",
        "HelicopterContext",
        "AirplaneContext",
        "CarContext",
        "TrackedContext",
        // vanilla character
        "CharacterWeaponInspectionContext",
        "CharacterFreelookMouseContext",
        "CharacterFreelookGamepadContext",
        "CharacterPlacementContext",
        "CharacterCompartmentContext",
        "CharacterWeaponAimContext",
        "CharacterWeaponContext",
        "CharacterMovementContext",
        "CharacterGeneralContext"
    };

    static string GetActiveContextName()
    {
        InputManager inputManager = GetGame().GetInputManager();
        if (inputManager)
        {
            foreach (string context : s_aContexts)
            {
                if (inputManager.IsContextActive(context))
                    return context;
            }
        }

        MenuManager menuManager = GetGame().GetMenuManager();
        if (menuManager)
        {
            MenuBase topMenu = menuManager.GetTopMenu();
            if (topMenu)
                return topMenu.Type().ToString();
        }

        return "-";
    }
}
