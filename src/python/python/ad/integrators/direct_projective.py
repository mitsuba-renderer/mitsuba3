from __future__ import annotations # Delayed parsing of type annotations

import drjit as dr
import mitsuba as mi

from .common import PSIntegrator, mis_weight, reattach_wi, reattach_wo

class DirectProjectiveIntegrator(PSIntegrator):
    r"""
    .. _integrator-direct_projective:

    Direct illumination projective sampling (:monosp:`direct_projective`)
    ---------------------------------------------------------------------

    .. pluginparameters::

     * - sppc
       - |int|
       - Number of samples per pixel used to estimate the continuous
         derivatives. Unless it is zero, this parameter is overriden by the
         ``spp`` argument of the `mitsuba.render()` method. If neither this parameter nor
         the ``spp`` argument are defined, the ``sample_count`` of the film's
         sampler will be used.

     * - sppp
       - |int|
       - Number of samples per pixel used to to estimate the gradients resulting
         from primary visibility changes (on the first segment of the light
         path: from the sensor to the first bounce) derivatives. Unless it is
         zero, this parameter is overriden by the ``spp`` argument of the
         `mitsuba.render()` method. If neither this parameter nor the ``spp`` argument are
         defined, the ``sample_count`` of the film's sampler will be used.

     * - sppi
       - |int|
       - Number of samples per pixel used to to estimate the gradients resulting
         from indirect visibility changes  derivatives. Unless it is zero, this
         parameter is overriden by the ``spp`` argument of the `mitsuba.render()` method.
         If neither this parameter nor the ``spp`` argument are defined, the
         ``sample_count`` of the film's sampler will be used.

     * - guiding
       - |string|
       - Guiding type, must be one of: "none", "grid", or "octree". This
         specifies the guiding method used for indirectly observed
         discontinuities. (Default: "octree")

     * - guiding_proj
       - |bool|
       - Whether or not to use projective sampling to generate the set of
         samples that are used to build the guiding structure. (Default: True)

     * - guiding_rounds
       - |int|
       - Number of sampling iterations used to build the guiding data structure.
         A higher number of rounds will use more samples and hence should result
         in a more accurate guiding structure. (Default: 1)

    This plugin implements a projective sampling direct illumination integrator
    with the following features:

    - Emitter sampling (a.k.a. next event estimation).

    - Projective sampling. This means that it can handle discontinuous
      visibility changes, such as a moving shape's gradients.

    - Detached sampling. This means that the properties of ideal specular
      objects (e.g., the IOR of a glass vase) cannot be optimized.

    See the paper :cite:`Zhang2023Projective` for details on projective
    sampling, and guiding structures for indirect visibility discontinuities.

    It is functionally equivalent with ``prb_projective`` when ``max_depth`` is set
    to be 2.

    .. warning::
        This integrator is not supported in variants which track polarization
        states.

    .. tabs::

        .. code-tab:: python

            'type': 'direct_projective',
            'sppc': 32,
            'sppp': 32,
            'sppi': 128,
            'guiding': 'octree',
            'guiding_proj': True,
            'guiding_rounds': 1
    """

    def __init__(self, props):
        super().__init__(props)

        # Override the max depth to 2 since this is a direct illumination
        # integrator
        self.max_depth = 2
        self.rr_depth = 2
        # Direct illumination integrators don't need radiative backpropagation
        self.radiative_backprop = False

        # Specify the seed ray generation strategy
        self.project_seed = props.get('project_seed', 'both')
        if self.project_seed not in ['both', 'bsdf', 'emitter']:
            raise Exception(f"Project seed must be one of 'both', 'bsdf', "
                            f"'emitter', got '{self.project_seed}'")


    def sample(self,
               mode: dr.ADMode,
               scene: mi.Scene,
               sampler: mi.Sampler,
               ray: mi.Ray3f,
               depth: mi.UInt32,
               δL: Optional[mi.Spectrum],
               state_in: Any,
               active: mi.Bool,
               project: bool = False,
               si_shade: Optional[mi.SurfaceInteraction3f] = None,
               **kwargs # Absorbs unused arguments
    ) -> Tuple[mi.Spectrum, mi.Bool, List[mi.Float], Any]:
        """
        See `PSIntegrator.sample` for a description of this interface and
        the role of the various parameters and return values.
        """
        del depth, δL, state_in, kwargs  # Unused

        # Rendering a primal image? (vs performing forward/reverse-mode AD)
        primal = mode == dr.ADMode.Primal

        # Should we use ``si_shade`` as the first interaction and ignore the ray?
        ignore_ray = si_shade is not None

        # Standard BSDF evaluation context
        bsdf_ctx = mi.BSDFContext()

        L = mi.Spectrum(0)

        # ---------------------- Direct emission ----------------------

        # Use `si_shade` as the first interaction or trace a ray to the first
        # interaction
        if ignore_ray:
            si = si_shade
        else:
            with dr.resume_grad(when=not primal):
                # The camera mask hides emitters marked as invisible
                si = scene.ray_intersect(
                    ray, ray_flags=mi.RayFlags.Default, coherent=True,
                    active=active,
                    ray_mask=mi.RayMask.Primary)

        # The emitter lookup reuses the camera mask so that escaped rays
        # ignore a hidden environment emitter
        with dr.resume_grad(when=not primal):
            emitter = si.emitter(scene, ray_mask=mi.RayMask.Primary, active=active)
            L += emitter.eval(si, active)

        active_next = active & si.is_valid() & (self.max_depth > 1)

        # Get the BSDF
        bsdf = si.bsdf()

        # ---------------------- Emitter sampling ----------------------

        # Is emitter sampling possible on the current vertex?
        active_em_ = active_next & bsdf.has_flag(mi.BSDFFlags.Smooth)

        # Emitter selection may skip emitters behind an opaque surface,
        # unless it is seen from the back (e.g., with a 'twosided' BSDF)
        two_sided = bsdf.has_flag(mi.BSDFFlags.Transmission) | \
                    (dr.dot(si.n, ray.d) >= 0)

        # If so, sample an emitter. The sample is detached, and its weight
        # is attached to the emitter and to the motion of 'si'.
        with dr.resume_grad(when=not primal):
            ds_em, emitter_val = scene.sample_emitter_direction(
                si, sampler.next_2d(active_em_), test_visibility=True,
                two_sided=two_sided, active=active_em_)
            active_em = active_em_ & (ds_em.pdf != 0.0)

            # Evaluate the BSDF (foreshortening term included)
            wo = si.to_local(ds_em.d)
            bsdf_val, bsdf_pdf = bsdf.eval_pdf(bsdf_ctx, si, wo, active_em)

            # Compute the detached MIS weight for the emitter sample
            mis_em = dr.select(ds_em.delta, 1.0, mis_weight(ds_em.pdf, bsdf_pdf))

            L[active_em] += bsdf_val * emitter_val * mis_em

        # ---------------------- BSDF sampling ----------------------

        # Perform detached BSDF sampling
        sample_bsdf, weight_bsdf = bsdf.sample(bsdf_ctx, si, sampler.next_1d(active_next),
                                               sampler.next_2d(active_next), active_next)
        active_bsdf = active_next & dr.any(mi.unpolarized_spectrum(weight_bsdf) != 0.0)
        delta_bsdf = sample_bsdf.is_delta()

        # Construct the BSDF sampled ray
        ray_bsdf = si.spawn_ray(si.to_world(sample_bsdf.wo))

        # A ray that leaves through a specular lobe, including a null one,
        # remains a camera ray.
        has_null = scene.has_null_shapes()
        null = sample_bsdf.is_null() if has_null else mi.Bool(False)
        ray_mask = dr.select(delta_bsdf, mi.RayMask.Primary,
                             mi.RayMask.Secondary)

        with dr.resume_grad(when=not primal):
            # Trace the BSDF sampled ray. Like shadow rays, it passes through
            # null surfaces so that both strategies reach the same emitters.
            si_bsdf, tr_bsdf = scene.ray_intersect_tr(
                ray_bsdf, active=active_bsdf, ray_mask=ray_mask)

            if dr.hint(not primal, mode='scalar'):
                # Re-compute `weight_bsdf` with AD attached only in the
                # differentiable phase. The direction to the next vertex and
                # the geometry term account for the motion of 'si'.
                wo, J = reattach_wo(si, si_bsdf, ray_bsdf, active_next)

                bsdf_val, bsdf_pdf = bsdf.eval_pdf(bsdf_ctx, si, wo, active_bsdf)

                # A null crossing continues with the null transmission instead
                if dr.hint(has_null, mode='scalar'):
                    null &= active_bsdf
                    bsdf_val[null] = bsdf.eval_null(si, null)
                    bsdf_pdf[null] = sample_bsdf.pdf

                inv_bsdf_pdf = dr.select(bsdf_pdf != 0, dr.rcp(bsdf_pdf), 0)
                weight_bsdf = dr.replace_grad(weight_bsdf, bsdf_val * dr.detach(inv_bsdf_pdf))
                weight_bsdf *= dr.relative_grad(J)

                # Account for the motion of 'si' in the incident direction
                # at the next vertex
                reattach_wi(si_bsdf, si.p)

            # Evaluate the emitter
            L_bsdf = si_bsdf.emitter(scene, ray_mask=ray_mask, active=active_bsdf).eval(si_bsdf, active_bsdf)

            # Compute the detached MIS weight for the BSDF sample
            ds_bsdf = mi.DirectionSample3f(scene, si=si_bsdf, ref=si)
            pdf_emitter = scene.pdf_emitter_direction(
                ref=si, ds=ds_bsdf, two_sided=two_sided,
                active=active_bsdf & ~delta_bsdf)
            mis_bsdf = dr.select(delta_bsdf, 1.0, mis_weight(sample_bsdf.pdf, pdf_emitter))

            L[active_bsdf] += weight_bsdf * tr_bsdf * L_bsdf * mis_bsdf

        # ---------------------- Seed rays for projection ----------------------

        guide_seed = []
        if project:
            if self.project_seed == "bsdf":
                # A BSDF sample can only be a valid seed ray if it intersects a
                # shape
                active_guide = active_bsdf & si_bsdf.is_valid()

                guide_seed = [dr.detach(ray_bsdf), mi.Bool(active_guide)]
            elif self.project_seed == "emitter":
                # Return emitter sampling rays including the ones that fail
                # `test_visibility`
                ray_em = si.spawn_ray_to(ds_em)
                ray_em.maxt = dr.largest(mi.Float)

                # Directions towards the interior have no contribution for
                # direct integrators
                active_guide = active_em_ & (dr.dot(si.n, ray_em.d) > 0)

                guide_seed = [dr.detach(ray_em), mi.Bool(active_guide)]
            elif self.project_seed == "both":
                # By default we use the emitter sample as the seed ray
                ray_seed = si.spawn_ray_to(ds_em)
                ray_seed.maxt = dr.largest(mi.Float)
                active_guide = active_em_ & (dr.dot(si.n, ray_seed.d) > 0)

                # Flip a coin only when both samples are valid
                mask_replace = (active_bsdf & si_bsdf.is_valid()) & \
                               ((sampler.next_1d() > 0.5) | ~active_guide)
                ray_seed[mask_replace] = ray_bsdf

                guide_seed = [dr.detach(ray_seed), active_guide | mask_replace]

        return L, active, [], guide_seed if project else None


    def sample_radiance_difference(self, scene, ss, curr_depth, sampler, wavelengths, active):
        if curr_depth == 1:

            # ----------- Estimate the radiance of the background -----------

            # The ray passes through null surfaces like a BSDF-sampled ray
            ray_bg = ss.spawn_ray(wavelengths)
            si_bg, tr_bg = scene.ray_intersect_tr(ray_bg, active=active)
            radiance_bg = tr_bg * si_bg.emitter(scene).eval(si_bg, active)

            # ----------- Estimate the radiance of the foreground -----------

            # For direct illumination integrators, only an area emitter can
            # contribute here. In order to get its contribution, we must create
            # a valid surface interaction object.
            pi_fg = dr.zeros(mi.PreliminaryIntersection3f)
            pi_fg.valid = active
            pi_fg.t = 1
            pi_fg.prim_index = ss.prim_index
            pi_fg.prim_uv = ss.uv
            pi_fg.shape = ss.shape

            # Create a dummy ray that we never perform ray-intersection with to
            # compute other fields in ``si``
            dummy_ray = mi.Ray3f(ss.p - ss.d, ss.d)
            dummy_ray.wavelengths = wavelengths

            # The ray origin is wrong, but this is fine if we only need the primal
            # radiance
            si_fg = scene.compute_surface_interaction(
                dummy_ray, pi_fg, mi.RayFlags.Default, active)

            # We know the incident direction is valid since this is the
            # foreground interaction. Overwrite the incident direction to avoid
            # potential issues introduced by smooth normals.
            si_fg.wi = mi.Vector3f(0, 0, 1)
            radiance_fg = ss.shape.emitter().eval(si_fg, active)
        elif curr_depth == 0:

            # ----------- Estimate the radiance of the background -----------
            ray_bg = ss.spawn_ray(wavelengths)
            radiance_bg, _, _, _ = self.sample(
                dr.ADMode.Primal, scene, sampler, ray_bg, curr_depth, None, None, active, False, None)

            # ----------- Estimate the radiance of the foreground -----------
            # Create a preliminary intersection point
            pi_fg = dr.zeros(mi.PreliminaryIntersection3f)
            pi_fg.valid = active
            pi_fg.t = 1
            pi_fg.prim_index = ss.prim_index
            pi_fg.prim_uv = ss.uv
            pi_fg.shape = ss.shape

            # Create a dummy ray that we never perform ray-intersection with to
            # compute other fields in ``si``
            dummy_ray = mi.Ray3f(ss.p - ss.d, ss.d)
            dummy_ray.wavelengths = wavelengths

            # The ray origin is wrong, but this is fine if we only need the primal
            # radiance
            si_fg = scene.compute_surface_interaction(
                dummy_ray, pi_fg, mi.RayFlags.Default, active)

            # If smooth normals are used, it is possible that the computed
            # shading normal near visibility silhouette points to the wrong side
            # of the surface. We fix this by clamping the shading frame normal
            # to the visible side.
            alpha = dr.dot(si_fg.sh_frame.n, ss.d)
            eps = dr.epsilon(alpha) * 100
            wrong_side = active & (alpha > -eps)

            # NOTE: In the following case, (1) a single sided BSDF is used,
            # (2) the silhouette sample is on an open boundary like an open
            # edge, and (3) we actually hit the back side of the surface,
            # the expected radiance is zero because no BSDF is defiend on
            # that side. But this shading frame correction will mistakenly
            # produce a non-zero radiance. Please use two-sided BSDFs if
            # this is a concern.

            # Remove the component of the shading frame normal that points to
            # the wrong side
            new_sh_normal = dr.normalize(
                si_fg.sh_frame.n - (alpha + eps) * ss.d)
            # `si_fg` surgery
            si_fg.sh_frame[wrong_side] = mi.Frame3f(new_sh_normal)
            si_fg.wi[wrong_side] = si_fg.to_local(-ss.d)
            si_fg.n = dr.mulsign(si_fg.n, dr.dot(si_fg.n, -ss.d))

            # Estimate the radiance starting from the surface interaction
            radiance_fg, _, _, _ = self.sample(
                dr.ADMode.Primal, scene, sampler, ray_bg, curr_depth, None, None, active, False, si_fg)

        else:
            raise Exception(f"Unexpected depth {curr_depth} in direct projective integrator")

        # Compute the radiance difference
        radiance_diff = radiance_fg - radiance_bg
        active_diff = active & (dr.max(dr.abs(radiance_diff)) > 0)

        return radiance_diff, active_diff


    def sample_importance(self, scene, sensor, ss, max_depth, sampler, wavelengths, active_):
        del max_depth  # Unused

        # Trace a ray to the camera ray intersection
        active = mi.Mask(active_)
        ss_importance = mi.SilhouetteSample3f(ss)
        ss_importance.d = -ss_importance.d
        ray_boundary = ss_importance.spawn_ray(wavelengths)
        si_boundary = scene.ray_intersect(ray_boundary,
                                          ray_flags=mi.RayFlags.Default,
                                          coherent=False,
                                          reorder=True,
                                          active=active)
        active &= si_boundary.is_valid()

        # Connect `si_boundary` to the sensor
        it = dr.zeros(mi.Interaction3f)
        it.p = si_boundary.p
        sensor_ds, sensor_weight = sensor.sample_direction(it, sampler.next_2d(active), active)
        active &= (sensor_ds.pdf != 0)

        # Transmittance towards the sensor (zero when occluded)
        cam_test_ray = si_boundary.spawn_ray_to(sensor_ds.p)
        tr = scene.ray_test_tr(cam_test_ray, active=active,
                               ray_mask=mi.RayMask.Primary)
        active &= dr.any(mi.unpolarized_spectrum(tr) != 0)

        # Evaluate the BSDF
        bsdf_ctx = mi.BSDFContext(mi.TransportMode.Importance)
        wo_local = si_boundary.to_local(sensor_ds.d)
        bsdf_val = si_boundary.bsdf().eval(
            bsdf_ctx, si_boundary, wo_local, active)
        active &= (dr.max(bsdf_val) != 0)

        importance = bsdf_val * sensor_weight * tr
        return importance, sensor_ds.uv, mi.UInt32(2), active

mi.register_integrator("direct_projective", lambda props: DirectProjectiveIntegrator(props))

del PSIntegrator
