#pragma once

#include <mitsuba/core/fwd.h>
#include <mitsuba/core/object.h>
#include <mitsuba/core/properties.h>
#include <mitsuba/core/spectrum.h>
#include <mitsuba/core/timer.h>
#include <mitsuba/core/filesystem.h>
#include <mitsuba/core/vector.h>
#include <mitsuba/render/fwd.h>
#include <mitsuba/render/imageblock.h>
#include <mitsuba/render/interaction.h>
#include <mitsuba/render/records.h>
#include <mitsuba/render/scene.h>
#include <mitsuba/render/shape.h>
#include <mitsuba/render/medium.h>

NAMESPACE_BEGIN(mitsuba)

/**
 * Abstract integrator base class, which does not make any assumptions
 * with regards to how radiance is computed.
 *
 * In Mitsuba, the different rendering techniques are collectively referred to
 * as *integrators*, since they perform integration over a high-dimensional
 * space. Each integrator represents a specific approach for solving the light
 * transport equation---usually favored in certain scenarios, but at the same
 * time affected by its own set of intrinsic limitations. Therefore, it is
 * important to carefully select an integrator based on user-specified accuracy
 * requirements and properties of the scene to be rendered.
 *
 * This is the base class of all integrators; it does not make any assumptions
 * on how radiance is computed, which allows for many different kinds of
 * implementations.
 */
template <typename Float, typename Spectrum>
class MI_EXPORT_LIB Integrator : public JitObject<Integrator<Float, Spectrum>> {
public:
    MI_IMPORT_TYPES(Scene, Sensor, Film)

    /**
     * Render the scene
     *
     * This function renders the scene from the viewpoint of ``sensor``. All
     * other parameters are optional and control different aspects of the
     * rendering process. In particular:
     *
     * Args:
     *     seed: This parameter controls the initialization of the random number
     *         generator. It is crucial that you specify different seeds (e.g., an
     *         increasing sequence) if subsequent ``render()`` calls should produce
     *         statistically independent images.
     *
     *     spp: Set this parameter to a nonzero value to override the number of
     *         samples per pixel. This value then takes precedence over whatever
     *         was specified in the construction of ``sensor->sampler()``.
     *         This parameter may be useful in research applications where an image
     *         must be rendered multiple times using different quality levels.
     *
     *     develop: If set to ``True``, the implementation post-processes the data stored
     *         in ``sensor->film()``, returning the resulting image as a
     *         `TensorXf`. Otherwise, it returns an empty tensor.
     *
     *     evaluate: This parameter is only relevant for JIT variants of Mitsuba (LLVM,
     *         CUDA). If set to ``True``, the rendering step evaluates the generated
     *         image. Otherwise, the returned tensor
     *         (``develop=true``) or modified film (``develop=false``)
     *         represent the rendering task as an unevaluated computation graph.
     *
     *     profile: If set to ``True``, the function logs timing information at
     *         the ``Info`` log level. In JIT variants, this separately reports
     *         the host time spent tracing the rendering task and the device
     *         time spent executing it (the latter requires ``evaluate=true``).
     */
    virtual TensorXf render(Scene *scene,
                            Sensor *sensor,
                            UInt32 seed = 0,
                            uint32_t spp = 0,
                            bool develop = true,
                            bool evaluate = true,
                            bool profile = false) = 0;

    /**
     * Render the scene
     *
     * This function is just a thin wrapper around the previous `render()`
     * overload. It accepts a sensor *index* instead and renders the scene
     * using sensor 0 by default.
     */
    TensorXf render(Scene *scene,
                    uint32_t sensor_index = 0,
                    UInt32 seed = 0,
                    uint32_t spp = 0,
                    bool develop = true,
                    bool evaluate = true,
                    bool profile = false);


    // =========================================================================
    // Default backwards and forwards differentiation
    // =========================================================================

    /**
     * Evaluates the forward-mode derivative of the rendering step.
     *
     * Forward-mode differentiation propagates gradients from scene parameters
     * through the simulation, producing a *gradient image* (i.e., the derivative
     * of the rendered image with respect to those scene parameters). The gradient
     * image is very helpful for debugging, for example to inspect the gradient
     * variance or visualize the region of influence of a scene parameter. It is
     * not particularly useful for simultaneous optimization of many parameters,
     * since multiple differentiation passes are needed to obtain separate
     * derivatives for each scene parameter. See `render_backward()`
     * for an efficient way of obtaining all parameter derivatives at once, or
     * simply use the `render()` abstraction that hides both
     * `render_forward()` and `render_backward()` behind
     * a unified interface.
     *
     * Before calling this function, you must first enable gradient tracking and
     * furthermore associate concrete input gradients with one or more scene
     * parameters, or the function will just return a zero-valued gradient image.
     * This is typically done by invoking ``dr.enable_grad()`` and
     * ``dr.set_grad()`` on elements of the `SceneParameters` data structure
     * that can be obtained via a call to `traverse()`.
     *
     * Note the default implementation of this functionality relies on naive
     * automatic differentiation (AD), which records a computation graph of the
     * primal rendering step that is subsequently traversed to propagate
     * derivatives. This tends to be relatively inefficient due to the need to
     * track intermediate program state. In particular, it means that
     * differentiation of nontrivial scenes at high sample counts will often run
     * out of memory. Integrators like ``rb`` (Radiative Backpropagation) and
     * ``prb`` (Path Replay Backpropagation) that are specifically designed for
     * differentiation can be significantly more efficient.
     *
     * Args:
     *     scene: The scene to be rendered differentially.
     *
     *     params: An arbitrary container of scene parameters that should receive
     *         gradients. Typically this will be an instance of type
     *         `SceneParameters` obtained via `traverse()`. However, it could
     *         also be a Python list/dict/object tree (DrJit will traverse it to find
     *         all parameters). Gradient tracking must be explicitly enabled for each of
     *         these parameters using ``dr.enable_grad(params['parameter_name'])`` (i.e.
     *         `render_forward()` will not do this for you). Furthermore,
     *         ``dr.set_grad(...)`` must be used to associate specific gradient values
     *         with each parameter.
     *
     *     sensor: Specify a sensor or a (sensor index) to render the scene from a
     *         different viewpoint. By default, the first sensor within the scene
     *         description (index 0) will take precedence.
     *
     *     seed: This parameter controls the initialization of the random number
     *         generator. It is crucial that you specify different seeds (e.g., an
     *         increasing sequence) if subsequent calls should produce statistically
     *         independent images (e.g. to de-correlate gradient-based optimization
     *         steps).
     *
     *     spp: Optional parameter to override the number of samples per pixel for the
     *         differential rendering step. The value provided within the original
     *         scene specification takes precedence if ``spp=0``.
     */
    virtual TensorXf render_forward(Scene* scene,
                                    void* params,
                                    Sensor *sensor,
                                    UInt32 seed = 0,
                                    uint32_t spp = 0);

    /**
     * Evaluates the forward-mode derivative of the rendering step.
     *
     * This function is just a thin wrapper around the previous `render_forward()`
     * function. It accepts a sensor *index* instead and renders the scene
     * using sensor 0 by default.
     */
    TensorXf render_forward(Scene* scene,
                            void* params,
                            uint32_t sensor_index = 0,
                            UInt32 seed = 0,
                            uint32_t spp = 0) {

        if (sensor_index >= scene->sensors().size())
            Throw("SamplingIntegrator::render_forward(): sensor index %i"
                  "is out of bounds!", sensor_index);

        return render_forward(scene,
                              params,
                              scene->sensors()[sensor_index].get(),
                              seed,
                              spp);
    }

    /**
     * Evaluates the reverse-mode derivative of the rendering step.
     *
     * Reverse-mode differentiation transforms image-space gradients into scene
     * parameter gradients, enabling simultaneous optimization of scenes with
     * millions of differentiable parameters. The function is invoked with an input
     * *gradient image* (``grad_in``) and transforms and accumulates these into
     * the gradient arrays of scene parameters that previously had gradient
     * tracking enabled.
     *
     * Before calling this function, you must first enable gradient tracking for
     * one or more scene parameters, or the function will not do anything. This is
     * typically done by invoking ``dr.enable_grad()`` on elements of the
     * `SceneParameters` data structure that can be obtained via a call
     * to `traverse()`. Use ``dr.grad()`` to query the resulting gradients of
     * these parameters once `render_backward()` returns.
     *
     * Note the default implementation of this functionality relies on naive
     * automatic differentiation (AD), which records a computation graph of the
     * primal rendering step that is subsequently traversed to propagate
     * derivatives. This tends to be relatively inefficient due to the need to
     * track intermediate program state. In particular, it means that
     * differentiation of nontrivial scenes at high sample counts will often run
     * out of memory. Integrators like ``rb`` (Radiative Backpropagation) and
     * ``prb`` (Path Replay Backpropagation) that are specifically designed for
     * differentiation can be significantly more efficient.
     *
     * Args:
     *     scene: The scene to be rendered differentially.
     *
     *     params: An arbitrary container of scene parameters that should receive
     *         gradients. Typically this will be an instance of type
     *         `SceneParameters` obtained via `traverse()`. However, it could
     *         also be a Python list/dict/object tree (DrJit will traverse it to find
     *         all parameters). Gradient tracking must be explicitly enabled for each of
     *         these parameters using ``dr.enable_grad(params['parameter_name'])`` (i.e.
     *         `render_backward()` will not do this for you).
     *
     *     grad_in: Gradient image that should be back-propagated.
     *
     *     sensor: Specify a sensor or a (sensor index) to render the scene from a
     *         different viewpoint. By default, the first sensor within the scene
     *         description (index 0) will take precedence.
     *
     *     seed: This parameter controls the initialization of the random number
     *         generator. It is crucial that you specify different seeds (e.g., an
     *         increasing sequence) if subsequent calls should produce statistically
     *         independent images (e.g. to de-correlate gradient-based optimization
     *         steps).
     *
     *     spp: Optional parameter to override the number of samples per pixel for the
     *         differential rendering step. The value provided within the original
     *         scene specification takes precedence if ``spp=0``.
     */
    virtual void render_backward(Scene* scene,
                                 void* params,
                                 const TensorXf& grad_in,
                                 Sensor* sensor,
                                 UInt32 seed = 0,
                                 uint32_t spp = 0);

    /**
     * Evaluates the reverse-mode derivative of the rendering step.
     *
     * This function is just a thin wrapper around the previous `render_backward()`
     * function. It accepts a sensor *index* instead and renders the scene
     * using sensor 0 by default.
     */
    void render_backward(Scene* scene,
                         void* params,
                         const TensorXf& grad_in,
                         uint32_t sensor_index = 0,
                         UInt32 seed = 0,
                         uint32_t spp = 0) {

        if (sensor_index >= scene->sensors().size())
            Throw("SamplingIntegrator::render_backward(): sensor index %i"
                  "is out of bounds!", sensor_index);

        return render_backward(scene,
                               params,
                               grad_in,
                               scene->sensors()[sensor_index].get(),
                               seed,
                               spp);
    }

    // =========================================================================

    /// Cancel a running render job (e.g. after receiving Ctrl-C)
    virtual void cancel();

    /**
     * Indicates whether `cancel()` or a timeout have occurred. Should be
     * checked regularly in the integrator's main loop so that timeouts are
     * enforced accurately.
     *
     * Note that accurate timeouts rely on ``m_render_timer``, which needs
     * to be reset at the beginning of the rendering phase.
     */
    bool should_stop() const {
        return m_stop || (m_timeout > 0.f &&
                          m_render_timer.value() > 1000.f * m_timeout);
    }

    /**
     * Return the names of AOV channels
     *
     * For integrators that return one or more *arbitrary output variables*
     * (AOVs), this function specifies a list of associated channel names.
     * Integrators that produce several images (e.g. ``aov``, ``moment``)
     * store each extra image in a group of channels named after the film's
     * base channels (e.g. ``name.R``, ``name.G``, ``name.B``). This is why
     * the film must be provided as an argument.
     */
    virtual std::vector<std::string> aov_names(const Film *film) const;

    /// Whether the deprecated ``hide_emitters`` flag was set (see `Scene`)
    bool hide_emitters() const { return m_hide_emitters; }

    MI_DECLARE_PLUGIN_BASE_CLASS(Integrator)

protected:
    /// Create an integrator
    Integrator(const Properties & props);

protected:
    /// Integrators should stop all work when this flag is set to ``True``.
    bool m_stop;

    /**
     * Maximum amount of time to spend rendering (excluding scene parsing).
     *
     * Specified in seconds. A negative values indicates no timeout.
     */
    float m_timeout;

    /// Timer used to enforce the timeout.
    Timer m_render_timer;

    /// Deprecated flag that hides all emitters from direct view
    bool m_hide_emitters;

    /// Identifier (if available)
    std::string m_id;

    MI_TRAVERSE_CB(Object)
};

/**
 * Abstract integrator that performs Monte Carlo sampling starting from
 * the sensor
 *
 * Subclasses of this interface must implement the `sample()` method, which
 * performs Monte Carlo integration to return an unbiased statistical estimate
 * of the radiance value along a given ray.
 *
 * The `render()` method then repeatedly invokes `sample_channels()` to compute
 * all pixels of the image. Its default implementation converts the estimate of
 * `sample()` into the film's base channels. Integrators that write further
 * channels (e.g. AOVs) override it along with `aov_names()`.
 */
template <typename Float, typename Spectrum>
class MI_EXPORT_LIB SamplingIntegrator : public Integrator<Float, Spectrum> {
public:
    MI_IMPORT_BASE(Integrator, should_stop, aov_names,
                    m_stop, m_timeout, m_render_timer, m_hide_emitters)
    MI_IMPORT_TYPES(Scene, Sensor, Film, ImageBlock, Medium, Sampler)

    /// Destructor
    ~SamplingIntegrator();

    /**
     * Sample the incident radiance along a ray.
     *
     * Args:
     *     scene: The underlying scene in which the radiance function should be sampled
     *
     *     sampler: A source of (pseudo-/quasi-) random numbers
     *
     *     ray: The ray along which radiance should be sampled
     *
     *     medium: If the ray is inside a medium, this parameter holds a pointer to that
     *         medium
     *
     *     active: A mask that indicates which SIMD lanes are active
     *
     * Returns:
     *     A tuple ``(spec, mask)`` where ``spec`` and ``mask`` specify the
     *     sampled spectrum and whether a surface or medium interaction was
     *     sampled. False mask entries indicate that the ray "escaped" the
     *     scene, in which case the returned spectrum contains the
     *     contribution of environment maps, if present. The mask can be used
     *     to estimate a suitable alpha channel of a rendered image.
     */
    virtual std::pair<Spectrum, Mask> sample(const Scene *scene,
                                             Sampler *sampler,
                                             const Ray3f &ray,
                                             const Medium *medium = nullptr,
                                             Mask active = true) const;

    /**
     * Sample the channels that a camera ray contributes to the film, i.e.
     * the film's base channels followed by the entries of `aov_names()`.
     *
     * The default implementation converts the estimate of `sample()` with
     * ``Film::prepare_sample()``. Integrators that nest others (e.g. ``aov``)
     * override it and let every nested integrator write its channels in turn.
     *
     * In C++, the function writes the channels to the array ``out`` and returns
     * a pointer just past the last one. In Python, it returns them as a list.
     *
     * Args:
     *     sensor: The sensor that generated ``ray``
     *
     *     ray_weight: The weight returned by ``Sensor::sample_ray()``
     */
    virtual Float *sample_channels(const Scene *scene,
                                   const Sensor *sensor,
                                   Sampler *sampler,
                                   const Ray3f &ray,
                                   const Spectrum &ray_weight,
                                   const Medium *medium,
                                   Float *out,
                                   Mask active) const;

    // =========================================================================
    // Integrator interface implementation
    // =========================================================================

    TensorXf render(Scene *scene,
                    Sensor *sensor,
                    UInt32 seed = 0,
                    uint32_t spp = 0,
                    bool develop = true,
                    bool evaluate = true,
                    bool profile = false) override;

    // =========================================================================

    MI_DECLARE_CLASS(SamplingIntegrator)
protected:
    SamplingIntegrator(const Properties &props);

    virtual void render_block(const Scene *scene,
                              const Sensor *sensor,
                              Sampler *sampler,
                              ImageBlock *block,
                              Float *aovs,
                              uint32_t sample_count,
                              UInt32 seed,
                              uint32_t block_id,
                              uint32_t block_size) const;

    /**
     * \brief Render a single sample at the given pixel position
     *
     * \c scale and \c offset map pixel coordinates to the unit square of the
     * crop window (\c 1 / crop_size and \c -crop_offset / crop_size).
     */
    void render_sample(const Scene *scene,
                       const Sensor *sensor,
                       Sampler *sampler,
                       ImageBlock *block,
                       Float *aovs,
                       const Vector2f &pos,
                       const Vector2f &scale,
                       const Vector2f &offset,
                       Mask active = true) const;

protected:

    /// Size of (square) image blocks to render in parallel (in scalar mode)
    uint32_t m_block_size;

    /**
     * Number of samples to compute for each pass over the image blocks.
     *
     * Must be a multiple of the total sample count per pixel.
     * If set to (uint32_t) -1, all the work is done in a single pass (default).
     */
    uint32_t m_samples_per_pass;

    MI_TRAVERSE_CB(Base)
};

/**
 * Abstract integrator that performs *recursive* Monte Carlo sampling
 * starting from the sensor
 *
 * This class is almost identical to `SamplingIntegrator`. It stores
 * additional fields that are helpful for recursive Monte Carlo techniques:
 * the maximum path depth, the depth at which the Russian Roulette path
 * termination technique should start to become active, and optional limits
 * on the magnitude of individual path contributions.
 */
template <typename Float, typename Spectrum>
class MI_EXPORT_LIB MonteCarloIntegrator
    : public SamplingIntegrator<Float, Spectrum> {
public:
    MI_IMPORT_BASE(SamplingIntegrator)
    MI_IMPORT_TYPES()

    /// Destructor
    ~MonteCarloIntegrator();

    /**
     * Clamp a single path contribution.
     *
     * Scales ``value`` down so that the mean of its absolute channel values
     * stays within ``clamp_direct`` (where ``direct`` is set) or
     * ``clamp_indirect``. Non-finite contributions are replaced by zero, and
     * a limit of zero disables the corresponding clamp.
     */
    Spectrum clamp_contribution(const Spectrum &value, const Mask &direct) const;

protected:
    /// Create an integrator
    MonteCarloIntegrator(const Properties &props);

    MI_DECLARE_CLASS(MonteCarloIntegrator)
protected:
    uint32_t m_max_depth;
    uint32_t m_rr_depth;
    ScalarFloat m_clamp_direct;
    ScalarFloat m_clamp_indirect;

    MI_TRAVERSE_CB(Base)
};

/**
 * Abstract adjoint integrator that performs Monte Carlo sampling
 * starting from the emitters.
 *
 * Subclasses of this interface must implement the `sample()` method, which
 * performs recursive Monte Carlo integration starting from an emitter and
 * directly accumulates the product of radiance and importance into the film.
 * The `render()` method then repeatedly invokes this estimator to compute
 * the rendered image.
 *
 * Note:
 *     The adjoint integrator does not support renderings with arbitrary
 *     output variables (AOVs).
 */
template <typename Float, typename Spectrum>
class MI_EXPORT_LIB AdjointIntegrator : public Integrator<Float, Spectrum> {
public:
    MI_IMPORT_BASE(Integrator, should_stop, aov_names, m_stop, m_timeout,
                    m_render_timer, m_hide_emitters)
    MI_IMPORT_TYPES(Scene, Sensor, Film, BSDF, BSDFPtr, ImageBlock, Sampler,
                     EmitterPtr)

    /// Destructor
    ~AdjointIntegrator();

    /**
     * Sample the incident importance and splat the product of
     * importance and radiance to the film.
     *
     * Args:
     *     scene: The underlying scene
     *
     *     sensor: A sensor from which rays should be sampled
     *
     *     sampler: A source of (pseudo-/quasi-) random numbers
     *
     *     block: An image block that will be updated during the sampling process
     *
     *     sample_scale: A scale factor that must be applied to each sample to account
     *         for the film resolution and number of samples.
     */
    virtual void sample(const Scene *scene, const Sensor *sensor,
                        Sampler *sampler, ImageBlock *block,
                        ScalarFloat sample_scale) const = 0;

    // =========================================================================
    // Integrator interface implementation
    // =========================================================================

    TensorXf render(Scene *scene,
                    Sensor *sensor,
                    UInt32 seed = 0,
                    uint32_t spp = 0,
                    bool develop = true,
                    bool evaluate = true,
                    bool profile = false) override;

    // =========================================================================

    MI_DECLARE_CLASS(AdjointIntegrator)

protected:
    /// Create an integrator
    AdjointIntegrator(const Properties &props);

protected:
    /**
     * Number of samples to compute for each pass over the image blocks.
     *
     * Must be a multiple of the total sample count per pixel.
     * If set to (size_t) -1, all the work is done in a single pass (default).
     */
    uint32_t m_samples_per_pass;

    /**
     * Longest visualized path depth (``-1`` = infinite).
     * A value of ``1`` will visualize only directly visible light sources.
     * ``2`` will lead to single-bounce (direct-only) illumination, and so on.
     */
    int m_max_depth;

    /// Depth to begin using russian roulette
    int m_rr_depth;

    MI_TRAVERSE_CB(Base)
};


MI_EXTERN_CLASS(Integrator)
MI_EXTERN_CLASS(SamplingIntegrator)
MI_EXTERN_CLASS(MonteCarloIntegrator)
MI_EXTERN_CLASS(AdjointIntegrator)
NAMESPACE_END(mitsuba)
