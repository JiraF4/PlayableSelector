/*
    Which zoom step a variable optic sits on, local to the machine that owns the weapon.

    Set on the FOV info alone: SelectZoomLevel would also overwrite m_fMagnification with the current step's
    zoom, and the base FOV is resolved from that, so the ocular would grow and shrink with the zoom while
    the player's circle stays fixed.
*/
modded class SCR_BaseVariableSightsFOVInfo
{
    void PS_SetIndex(int index)
    {
        if (index < 0 || index >= GetCount() || index == GetCurrentIndex())
            return;

        SetIndex(index);
    }

    // the interpolation towards the selected step only runs while the engine ticks the sights, which it
    // does not on a remote proxy; vanilla drives it the same way in CharacterCameraADSVehicle
    void PS_Update(IEntity owner, BaseSightsComponent sights, float timeSlice)
    {
        OnUpdate(owner, sights, timeSlice);
    }
}
