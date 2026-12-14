/*
    Vanilla builds the PiP render path strictly around the locally controlled character - the camera,
    render target and scope material are never created for a remote weapon, and UpdateScopeMaterial()
    resolves through GetLocalControlledEntity(). Both are taught that the spectated character is "our"
    character as far as rendering goes.
*/
modded class SCR_2DPIPSightsComponent
{
    override protected bool IsLocalControlledEntity(IEntity pEntity, bool checkHierarchy = true)
    {
        if (super.IsLocalControlledEntity(pEntity, checkHierarchy))
            return true;

        if (!PS_FirstPersonSpectatorView.IsDrivenSights(this))
            return false;

        IEntity spectated = PS_FirstPersonSpectatorView.GetSpectatedCharacter();
        if (!spectated || !pEntity)
            return false;

        if (spectated != pEntity && !(checkHierarchy && spectated.GetRootParent() == pEntity.GetRootParent()))
            return false;

        m_ControlledEntity = spectated;     // super cleared it on its way out
        return true;
    }

    //------------------------------------------------------------------------------------------------
    /*
        On the body the PiP camera pose and the scope material come from the sender (PS_PresentOnBody).
        Vanilla's post frame update would work them out again against the real weapon, which trails the
        body, and write a shaking parallax rotation over ours - the front sight wobbling in the scope.
    */
    override void UpdateCamera(float timeSlice)
    {
        if (m_PS_BodySight)
            return;

        super.UpdateCamera(timeSlice);
    }

    override void UpdateScopeMaterial()
    {
        if (m_PS_BodySight)
            return;

        ChimeraCharacter spectated = PS_FirstPersonSpectatorView.GetSpectatedCharacter();
        if (!spectated)
        {
            super.UpdateScopeMaterial();
            return;
        }

        PS_UpdateScopeMaterial(spectated);
    }

    protected void PS_UpdateScopeMaterial(notnull ChimeraCharacter character)
    {
        array<float> values = {};
        if (PS_ComputeScopeMaterial(character, values))
            PS_ApplyScopeMaterial(values, 0);
    }

    //------------------------------------------------------------------------------------------------
    // Spectator body, see PS_FirstPersonOptic
    //------------------------------------------------------------------------------------------------
    protected IEntity m_PS_BodySight;     // the body's copy of our owner, while we render onto it
    protected IEntity m_PS_BodyCameraParent;  // the body part our PiP camera hangs on meanwhile
    /*
        Set while the camera and the texture are on the body. The two references above go null with the
        body's parts when it is rebuilt or released before us, and the camera then hangs on nothing.
    */
    protected bool m_bPS_OnBody;

    /*
        Spectated player: the PIP values, see PS_FirstPersonOptic - the PiP FOV, the PiP camera against the sight
        and the scope material. False, leaving values alone, while PiP is off.
    */
    bool PS_WriteOpticValues(notnull ChimeraCharacter character, notnull array<float> values)
    {
        if (!m_bPIPIsEnabled || !m_PIPCamera || !m_pMaterial)
            return false;

        array<float> material = {};
        if (!PS_ComputeScopeMaterial(character, material))
            return false;

        IEntity owner = GetOwner();
        vector cameraInSight[4];
        /*
            Through the hierarchy, never from two world transforms: vanilla can hang the PiP camera on
            something other than our owner, and two world poses differ by a different rounding every frame.
        */
        if (m_PIPCamera.GetParent() == owner)
            m_PIPCamera.GetLocalTransform(cameraInSight);
        else if (m_PIPCamera.GetRootParent() != owner.GetRootParent() || !SCR_EntityHelper.GetRelativeLocalTransform(owner, m_PIPCamera, cameraInSight))
        {
            vector ownerWorld[4], cameraWorld[4];
            owner.GetWorldTransform(ownerWorld);
            m_PIPCamera.GetWorldTransform(cameraWorld);
            Math3D.MatrixInvMultiply4(ownerWorld, cameraWorld, cameraInSight);
        }

        values.Clear();
        values.Insert(m_PIPCamera.GetVerticalFOV());
        PS_FirstPersonOptic.AddPipTransform(cameraInSight, values);
        values.InsertAll(material);
        return true;
    }

    /*
        Watcher: the PiP camera moves onto the body's sight, the scope texture onto the body's lens,
        and the sender's values stand in for what vanilla would work out against the trailing weapon.
    */
    void PS_PresentOnBody(notnull PS_FirstPersonBody body, notnull IEntity sightPart, notnull array<float> values, float timeSlice)
    {
        if (!m_bPIPIsEnabled || !m_PIPCamera || values.Count() != PS_FirstPersonOptic.PIP_VALUES)
            return;

        vector cameraInSight[4], cameraLocal[4];
        PS_FirstPersonOptic.GetPipTransform(values, cameraInSight);
        IEntity cameraParent = body.GetPresentedOpticParent(cameraInSight, cameraLocal);
        if (!cameraParent)
            return;

        if (m_PIPCamera.GetParent() != cameraParent)
        {
            if (m_PIPCamera.GetParent())
                m_PIPCamera.GetParent().RemoveChild(m_PIPCamera, false);

            cameraParent.AddChild(m_PIPCamera, -1, EAddChildFlags.AUTO_TRANSFORM);
        }

        if (m_PS_BodySight != sightPart && m_wRenderTargetTextureWidget)
        {
            m_wRenderTargetTextureWidget.RemoveRenderTarget(GetOwner());
            if (m_PS_BodySight)
                m_wRenderTargetTextureWidget.RemoveRenderTarget(m_PS_BodySight);

            m_wRenderTargetTextureWidget.SetRenderTarget(sightPart);
        }

        m_PS_BodySight = sightPart;
        m_PS_BodyCameraParent = cameraParent;
        m_bPS_OnBody = true;

        m_PIPCamera.SetLocalTransform(cameraLocal);
        m_PIPCamera.SetVerticalFOV(values[0]);
        m_PIPCamera.ApplyTransform(timeSlice);

        if (m_pMaterial)
            PS_ApplyScopeMaterial(values, 8);
    }

    // back onto the real weapon - before the body goes away or the PiP is torn down
    void PS_ReleaseBody()
    {
        if (!m_bPS_OnBody)
            return;

        IEntity owner = GetOwner();
        bool hasOwner = owner && !owner.IsDeleted();

        // on a body part still, or left on nothing by the body's parts going first
        if (m_PIPCamera)
        {
            IEntity cameraParent = m_PIPCamera.GetParent();
            if (!cameraParent || cameraParent == m_PS_BodyCameraParent || PS_FirstPersonBodyPart.Cast(cameraParent))
            {
                if (cameraParent)
                    cameraParent.RemoveChild(m_PIPCamera, false);

                // where CreateCamera hangs it: usually the weapon rather than our owner, at its own offset
                if (hasOwner)
                {
                    vector cameraLocal[4];
                    IEntity vanillaParent = GetCameraLocalTransform(cameraLocal);
                    if (vanillaParent && !vanillaParent.IsDeleted())
                    {
                        vanillaParent.AddChild(m_PIPCamera, -1, EAddChildFlags.AUTO_TRANSFORM);
                        m_PIPCamera.SetLocalTransform(cameraLocal);
                    }
                    else
                    {
                        owner.AddChild(m_PIPCamera, -1, EAddChildFlags.AUTO_TRANSFORM);
                    }
                }
            }
        }

        if (m_wRenderTargetTextureWidget)
        {
            if (m_PS_BodySight)
                m_wRenderTargetTextureWidget.RemoveRenderTarget(m_PS_BodySight);

            if (m_bPIPIsEnabled && hasOwner)
                m_wRenderTargetTextureWidget.SetRenderTarget(owner);
        }

        m_PS_BodySight = null;
        m_PS_BodyCameraParent = null;
        m_bPS_OnBody = false;
    }

    override protected void Destroy()
    {
        PS_ReleaseBody();
        super.Destroy();
    }

    // order as written by PS_ComputeScopeMaterial
    protected void PS_ApplyScopeMaterial(notnull array<float> values, int offset)
    {
        if (!m_pMaterial || values.Count() < offset + PS_FirstPersonOptic.PIP_MATERIAL_VALUES)
            return;

        m_pMaterial.SetParamByIndex(m_iVignetteCenterXIndex, values[offset]);
        m_pMaterial.SetParamByIndex(m_iVignetteCenterYIndex, values[offset + 1]);
        m_pMaterial.SetParamByIndex(m_iVignettePowerIndex, values[offset + 2]);
        m_pMaterial.SetParamByIndex(m_iEdgeCenterXIndex, values[offset + 3]);
        m_pMaterial.SetParamByIndex(m_iEdgeCenterYIndex, values[offset + 4]);
        m_pMaterial.SetParamByIndex(m_iEdgeMinIndex, values[offset + 5]);
        m_pMaterial.SetParamByIndex(m_iEdgeMaxIndex, values[offset + 6]);
        m_pMaterial.SetParamByIndex(m_iReticleScaleIndex, values[offset + 7]);
        m_pMaterial.SetParamByIndex(m_iReticleOffsetXIndex, values[offset + 8]);
        m_pMaterial.SetParamByIndex(m_iReticleOffsetYIndex, values[offset + 9]);

        float reticleRGBA[4] = { values[offset + 10], values[offset + 11], values[offset + 12], values[offset + 13] };
        m_pMaterial.SetParamByIndex(m_iReticleColorIndex, reticleRGBA);
    }

    /*
        Copied from SCR_2DPIPSightsComponent::UpdateScopeMaterial (Game/Weapon/Sights/) with three changes:
        the character is an argument, the weapon manager is the one that owns the sights rather than always
        the character's, and the camera is converted to model space explicitly. Re-sync on game updates.
        Writes the 14 values in the order PS_ApplyScopeMaterial reads them, instead of setting them.
    */
    protected bool PS_ComputeScopeMaterial(notnull ChimeraCharacter character, notnull array<float> values)
    {
        if (!m_pMaterial || !m_PIPCamera)
            return false;

        CameraManager cameraManager = GetGame().GetCameraManager();
        if (!cameraManager)
            return false;

        BaseWeaponManagerComponent weaponManager = PS_FirstPersonSpectatorComponent.GetActiveWeaponManager(character);
        if (!weaponManager)
            return false;

        CameraBase mainCamera = cameraManager.CurrentCamera();
        if (!mainCamera)
            return false;

        // vanilla's GetLocalTransform() works only because the player's ADS camera is parented to the
        // character; ours has no parent, and a world transform here blacks out the parallax vignette
        vector characterTransform[4], cameraTransform[4], mainCam[4];
        character.GetWorldTransform(characterTransform);
        mainCamera.GetWorldTransform(cameraTransform);
        Math3D.MatrixInvMultiply4(characterTransform, cameraTransform, mainCam);

        vector sightsLSCam[4];
        float fov;
        if (!weaponManager.GetCurrentSightsCameraTransform(sightsLSCam, fov))
            return false;

        SCR_2DPIPSightsComponentClass data = SCR_2DPIPSightsComponentClass.Cast(GetComponentData(GetOwner()));
        if (!data)
            return false;

        // project the scope onto the reticle plane; the camera sits at the origin of this space
        vector scopePosCam = sightsLSCam[3] - mainCam[3];
        vector scopeFwd = sightsLSCam[2];
        vector camFwd = mainCam[2];

        float ns = vector.Dot(camFwd, scopeFwd);
        float nP = vector.Dot(scopePosCam, scopeFwd);
        float t = nP / ns;

        float distance = Math.AbsFloat(t) - data.GetCenterDistance();

        float distancePower;
        if (distance > 0)
            distancePower = data.GetDistanceMoveFar();
        else
            distancePower = data.GetDistanceMoveNear();

        float fc = 1 - 1 / (Math.Log2(distancePower * Math.AbsFloat(distance) + 2));
        float vignettePower = Math.Clamp(fc * 100, data.GetBasicParallax(), data.GetMaxParallax());

        // every effect below is relative to the actual FOV of the PIP surface
        float pipFOV = m_PIPCamera.GetVerticalFOV();

        float vignetteParallaxScale;
        if (m_fObjectiveFov > 0)
            vignetteParallaxScale = data.GetVignetteParallaxScale() / (m_fObjectiveFov * m_fObjectiveScale);

        values.Insert(-m_fParallaxX * vignetteParallaxScale / pipFOV);
        values.Insert(-m_fParallaxY * vignetteParallaxScale / pipFOV);
        values.Insert(vignettePower);

        float reticlePIPScale = data.GetReticlePIPScale();

        values.Insert(m_fParallaxX * reticlePIPScale / pipFOV);
        values.Insert(m_fParallaxY * reticlePIPScale / pipFOV);

        float edgeSize = m_fObjectiveFov * m_fObjectiveScale * m_fEdgeScale / pipFOV;
        values.Insert(0.5 * reticlePIPScale * edgeSize * edgeSize * data.GetObjectivePIPEdgeMin());
        values.Insert(0.5 * reticlePIPScale * edgeSize * edgeSize * data.GetObjectivePIPEdgeMax());

        values.Insert(m_fReticleScale / reticlePIPScale);
        values.Insert(m_fReticleScale * (m_fParallaxX + m_fReticleOffsetX) / pipFOV);
        values.Insert(m_fReticleScale * (m_fParallaxY + m_fCurrentReticleOffsetY) / pipFOV);

        values.Insert(m_cReticleColor.R());
        values.Insert(m_cReticleColor.G());
        values.Insert(m_cReticleColor.B());
        values.Insert(m_cReticleColor.A());
        return true;
    }
}
