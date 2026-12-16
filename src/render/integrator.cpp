#include <mutex>
#include <atomic>

#include <drjit/morton.h>
#include <drjit/idiv.h>
#include <mitsuba/core/fwd.h>
#include <mitsuba/core/profiler.h>
#include <mitsuba/core/progress.h>
#include <mitsuba/core/spectrum.h>
#include <mitsuba/core/timer.h>
#include <mitsuba/core/util.h>
#include <mitsuba/core/fstream.h>
#include <nanothread/nanothread.h>
#include <mitsuba/render/film.h>
#include <mitsuba/render/integrator.h>
#include <mitsuba/render/sampler.h>
#include <mitsuba/render/sensor.h>
#include <mitsuba/render/spiral.h>
#include <nanothread/nanothread.h>

NAMESPACE_BEGIN(mitsuba)

// -----------------------------------------------------------------------------

/**
 * \brief Optional timing of the JIT rendering paths
 *
 * This class uses a pair of Dr.Jit event to determine the device-side execution
 * time.
 */
template <typename Float> class RenderProfiler {
public:
    RenderProfiler(bool enabled) {
        if constexpr (dr::is_jit_v<Float>) {
            if (enabled && !jit_flag(JitFlag::FreezingScope) &&
                !dr::is_metal_v<Float>) {
                m_start = jit_event_create(dr::backend_v<Float>, 1);
                m_end   = jit_event_create(dr::backend_v<Float>, 1);
                jit_event_record(m_start);
            }
        }
    }

    ~RenderProfiler() {
        if (m_start) {
            jit_event_destroy(m_start);
            jit_event_destroy(m_end);
        }
    }

    /// Stop the host timer once all work has been queued
    void host_done() {
        m_host_time = (float) m_timer.value();
        if (m_end)
            jit_event_record(m_end);
    }

    /// Format the results. The device time requires a prior synchronization.
    std::string summary(bool evaluated) const {
        std::string result = util::time_string(m_host_time, true) + " trace time";
        if (evaluated && m_end)
            result += ", " +
                      util::time_string(jit_event_elapsed_time(m_start, m_end), true) +
                      " device time";
        return result;
    }

private:
    Timer m_timer;
    JitEvent m_start = nullptr, m_end = nullptr;
    float m_host_time = 0.f;
};

// -----------------------------------------------------------------------------

MI_VARIANT Integrator<Float, Spectrum>::Integrator(const Properties &props)
    : JitObject<Integrator>(props.id()), m_stop(false) {
    m_timeout = props.get<ScalarFloat>("timeout", -1.f);

    // Deprecated flag that hides all emitters from direct view. The Scene
    // constructor implements it by marking every emitter as invisible.
    m_hide_emitters = props.get<bool>("hide_emitters", false);
    if (m_hide_emitters)
        Log(Warn, "The \"hide_emitters\" integrator parameter is deprecated. "
                  "Set the \"visible\" parameter of the desired emitters to "
                  "false instead.");
}

MI_VARIANT typename Integrator<Float, Spectrum>::TensorXf
Integrator<Float, Spectrum>::render(Scene *scene,
                                    uint32_t sensor_index,
                                    UInt32 seed,
                                    uint32_t spp,
                                    bool develop,
                                    bool evaluate,
                                    bool profile) {
    if (sensor_index >= scene->sensors().size())
        Throw("Scene::render(): sensor index %i is out of bounds!", sensor_index);

    return render(scene, scene->sensors()[sensor_index].get(),
                  seed, spp, develop, evaluate, profile);
}

MI_VARIANT typename Integrator<Float, Spectrum>::TensorXf
Integrator<Float, Spectrum>::render_forward(Scene* scene,
                                            void* /*params*/,
                                            Sensor *sensor,
                                            UInt32 seed,
                                            uint32_t spp) {
    auto forward_gradients = [&]() -> TensorXf {
        render(scene, sensor, seed, spp, false, false);
        TensorXf image = sensor->film()->develop(false);

        // The image may not depend on any differentiable parameter, e.g.
        // when an integrator only produces geometric AOVs
        if (!dr::grad_enabled(image))
            return TensorXf(dr::zeros<Float>(image.array().size()), 3,
                            image.shape().data());

        // Keep the input gradients, integrators that compose several passes
        // (e.g. 'aov') need them again for the following passes
        dr::forward_to(image, dr::ADFlag::ClearEdges | dr::ADFlag::ClearInterior);
        return TensorXf(dr::grad(image.array()), 3, image.shape().data());
    };

    if constexpr (dr::is_jit_v<Float>) {
        // Recorded loops cannot be differentiated, so let's disable them
        dr::scoped_set_flag scope(JitFlag::LoopRecord, false);
        return forward_gradients();
    } else {
        return forward_gradients();
    }
}

MI_VARIANT void
Integrator<Float, Spectrum>::render_backward(Scene* scene,
                                             void* /*params */,
                                             const TensorXf& grad_in,
                                             Sensor* sensor,
                                             UInt32 seed,
                                             uint32_t spp) {
    auto backward_gradients = [&]() -> void {
        render(scene, sensor, seed, spp, false, false);
        TensorXf image = sensor->film()->develop(false);
        dr::backward_from((image * grad_in).array(),
                          dr::ADFlag::Default | dr::ADFlag::AllowNoGrad);
    };

    if constexpr (dr::is_jit_v<Float>) {
        // Recorded loops cannot be differentiated, so let's disable them
        dr::scoped_set_flag scope(JitFlag::LoopRecord, false);
        backward_gradients();
    } else {
        backward_gradients();
    }
}

MI_VARIANT std::vector<std::string>
Integrator<Float, Spectrum>::aov_names(const Film * /* film */) const {
    return { };
}

MI_VARIANT void Integrator<Float, Spectrum>::cancel() {
    m_stop = true;
}

MI_VARIANT SamplingIntegrator<Float, Spectrum>::SamplingIntegrator(const Properties &props)
    : Base(props) {

    m_block_size = props.get<uint32_t>("block_size", 0);

    // If a block size is specified, ensure that it is a power of two
    uint32_t block_size = math::round_to_power_of_two(m_block_size);
    if (m_block_size > 0 && block_size != m_block_size) {
        Log(Warn, "Setting block size from %i to next higher power of two: %i", m_block_size,
            block_size);
        m_block_size = block_size;
    }

    m_samples_per_pass = props.get<uint32_t>("samples_per_pass", (uint32_t) -1);
    if (m_samples_per_pass != (uint32_t) -1) {
        Log(Warn, "The 'samples_per_pass' is deprecated, as a poor choice of "
                  "this parameter can have a detrimental effect on performance. "
                  "Please leave it undefined; Mitsuba will then automatically "
                  "choose the necessary number of passes.");
    }
}

MI_VARIANT SamplingIntegrator<Float, Spectrum>::~SamplingIntegrator() { }

// render_sample(), optionally evaluating the channels before the splat
template <typename Float, typename Spectrum>
static void
render_sample_impl(const SamplingIntegrator<Float, Spectrum> *integrator,
                   const Scene<Float, Spectrum> *scene,
                   const Sensor<Float, Spectrum> *sensor,
                   Sampler<Float, Spectrum> *sampler,
                   ImageBlock<Float, Spectrum> *block, Float *aovs,
                   const Vector<Float, 2> &pos,
                   const Vector<Float, 2> &scale,
                   const Vector<Float, 2> &offset,
                   dr::mask_t<Float> active, bool stage);

MI_VARIANT typename SamplingIntegrator<Float, Spectrum>::TensorXf
SamplingIntegrator<Float, Spectrum>::render(Scene *scene,
                                            Sensor *sensor,
                                            UInt32 seed,
                                            uint32_t spp,
                                            bool develop,
                                            bool evaluate,
                                            bool profile) {
    ScopedPhase sp(ProfilerPhase::Render);
    m_stop = false;

    // Render on a larger film if the 'high quality edges' feature is enabled
    Film *film = sensor->film();
    ScalarVector2u film_size = film->crop_size();
    if (film->sample_border())
        film_size += 2 * film->rfilter()->border_size();

    // Potentially adjust the number of samples per pixel if spp != 0
    Sampler *sensor_sampler = sensor->sampler();
    if (spp)
        sensor_sampler->set_sample_count(spp);
    spp = sensor_sampler->sample_count();

    uint32_t spp_per_pass = (m_samples_per_pass == (uint32_t) -1)
                                    ? spp
                                    : std::min(m_samples_per_pass, spp);

    if ((spp % spp_per_pass) != 0)
        Throw("sample_count (%d) must be a multiple of spp_per_pass (%d).",
              spp, spp_per_pass);

    uint32_t n_passes = spp / spp_per_pass;

    // Determine output channels and prepare the film with this information.
    // The box filter places each sample in a single pixel with unit weight,
    // hence every pixel of a vectorized render has the same total weight.
    ScalarFloat pixel_weight = 0.f;
    if (dr::is_jit_v<Float> && film->rfilter()->is_box_filter())
        pixel_weight = (ScalarFloat) spp;
    size_t n_channels = film->prepare(aov_names(film), pixel_weight);

    // Start the render timer (used for timeouts & log messages)
    m_render_timer.reset();

    TensorXf result;
    if constexpr (!dr::is_jit_v<Float>) {
        // Render on the CPU using a spiral pattern
        uint32_t n_threads = (uint32_t) pool_size();

        Log(Info, "Starting render job (%ux%u, %u sample%s,%s %u thread%s)",
            film_size.x(), film_size.y(), spp, spp == 1 ? "" : "s",
            n_passes > 1 ? tfm::format(" %u passes,", n_passes) : "", n_threads,
            n_threads == 1 ? "" : "s");

        if (m_timeout > 0.f)
            Log(Info, "Timeout specified: %.2f seconds.", m_timeout);

        // If no block size was specified, find size that is good for parallelization
        uint32_t block_size = m_block_size;
        if (block_size == 0) {
            block_size = MI_BLOCK_SIZE; // 32x32
            while (true) {
                // Ensure that there is a block for every thread
                if (block_size == 1 || dr::prod((film_size + block_size - 1) /
                                                 block_size) >= n_threads)
                    break;
                block_size /= 2;
            }
        }

        Spiral spiral(film_size, film->crop_offset(), block_size, n_passes);

        std::mutex mutex;
        ref<ProgressReporter> progress;
        Logger* logger = mitsuba::logger();
        if (logger && Info >= logger->log_level())
            progress = new ProgressReporter("Rendering");

        // Total number of blocks to be handled, including multiple passes.
        uint32_t total_blocks = spiral.block_count() * n_passes,
                 blocks_done = 0;

        // Grain size for parallelization
        uint32_t grain_size = std::max(total_blocks / (4 * n_threads), 1u);

        // Avoid overlaps in RNG seeding RNG when a seed is manually specified
        seed *= dr::prod(film_size);

        dr::parallel_for(
            dr::blocked_range<uint32_t>(0, total_blocks, grain_size),
            [&](const dr::blocked_range<uint32_t> &range) {
                // Fork a non-overlapping sampler for the current worker
                ref<Sampler> sampler = sensor->sampler()->fork();

                ref<ImageBlock> block = film->create_block(
                    ScalarVector2u(block_size) /* size */,
                    false /* normalize */,
                    true /* border */);

                std::unique_ptr<Float[]> aovs(new Float[n_channels]);

                // Render up to 'grain_size' image blocks
                for (uint32_t i = range.begin();
                     i != range.end() && !should_stop(); ++i) {
                    auto [offset, size, block_id] = spiral.next_block();
                    Assert(dr::prod(size) != 0);

                    if (film->sample_border())
                        offset -= film->rfilter()->border_size();

                    block->set_size(size);
                    block->set_offset(offset);

                    render_block(scene, sensor, sampler, block, aovs.get(),
                                 spp_per_pass, seed, block_id, block_size);

                    film->put_block(block);

                    // Critical section: update progress bar
                    if (progress) {
                        std::lock_guard<std::mutex> lock(mutex);
                        blocks_done++;
                        progress->update(blocks_done / (float) total_blocks);
                    }
                }
            }
        );

        if (develop)
            result = film->develop();

        if (profile && !m_stop)
            Log(Info, "Rendering finished (%s render time)",
                util::time_string((float) m_render_timer.value(), true));
    } else {
        size_t wavefront_size = (size_t) film_size.x() *
                                (size_t) film_size.y() * (size_t) spp_per_pass,
               wavefront_size_limit = 0xffffffffu;

        if (wavefront_size > wavefront_size_limit) {
            spp_per_pass /=
                (uint32_t)((wavefront_size + wavefront_size_limit - 1) /
                           wavefront_size_limit);
            n_passes       = spp / spp_per_pass;
            wavefront_size = (size_t) film_size.x() * (size_t) film_size.y() *
                             (size_t) spp_per_pass;

            Log(Warn,
                "The requested rendering task involves %zu Monte Carlo "
                "samples, which exceeds the upper limit of 2^32 = 4294967296 "
                "for this variant. Mitsuba will instead split the rendering "
                "task into %zu smaller passes to avoid exceeding the limits.",
                wavefront_size, n_passes);
        }

        RenderProfiler<Float> profiler(profile);

        Log(Info, "Starting render job (%ux%u, %u sample%s%s)",
            film_size.x(), film_size.y(), spp, spp == 1 ? "" : "s",
            n_passes > 1 ? tfm::format(", %u passes", n_passes) : "");

        if (n_passes > 1 && !evaluate) {
            Log(Warn, "render(): forcing 'evaluate=true' since multi-pass "
                      "rendering was requested.");
            evaluate = true;
        }

        // Use a private sampler copy. Seeding the sensor's own sampler would
        // add JIT variables to the scene and force frozen functions to re-record.
        ref<Sampler> sampler = sensor->sampler()->clone();

        // Inform the sampler about the passes (needed in vectorized modes)
        sampler->set_samples_per_wavefront(spp_per_pass);

        // Seed the underlying random number generators, if applicable
        sampler->seed(seed, (uint32_t) wavefront_size);

        // Allocate a large image block that will receive the entire rendering
        ref<ImageBlock> block = film->create_block();

        // Only use the ImageBlock coalescing feature when rendering enough samples
        block->set_coalesce(block->coalesce() && spp_per_pass >= 4);

        // Keep the resolution and crop window out of the generated code
        typename Film::LaunchParams lp = film->launch_params();

        dr::divisor<uint32_t> spp_div_s(spp_per_pass);
        dr::divisor<UInt32> spp_div(dr::opaque<UInt32>(spp_div_s.multiplier),
                                    dr::opaque<UInt32>(spp_div_s.shift)),
                            width_div(lp.width_mul, lp.width_shift);

        int32_t border = film->sample_border() ? (int32_t) film->rfilter()->border_size() : 0;
        UInt32 width = lp.crop_size.x() + (uint32_t) (2 * border);

        // Consecutive lanes hold the samples of one pixel (needed by coalescing)
        UInt32 idx   = dr::arange<UInt32>((uint32_t) wavefront_size),
               pixel = spp_div(idx),
               y     = width_div(pixel),
               x     = dr::fnmadd(y, width, pixel);

        Vector2i pos = Vector2i(Int32(x), Int32(y)) + (Point2i(lp.crop_offset) - border);

        // Mapping from pixel coordinates to the unit square of the crop window
        Vector2f scale  = 1.f / Vector2f(lp.crop_size),
                 offset = -Vector2f(lp.crop_offset) * scale;

        std::unique_ptr<Float[]> aovs(new Float[n_channels]);

        /* On CUDA, splat in a separate kernel: the warp-level reduction in
           ImageBlock::put() is slow in the OptiX kernel, where warps have
           diverged. Single pass only, and the channels must fit in 1 GiB. */
        bool stage = dr::is_cuda_v<Float> && evaluate && n_passes == 1 &&
                     jit_flag(JitFlag::ScatterReduceLocal) &&
                     !jit_flag(JitFlag::SymbolicScope) &&
                     wavefront_size * n_channels <=
                         ((size_t) 1 << 30) / sizeof(ScalarFloat);

        // Potentially render multiple passes
        for (size_t i = 0; i < n_passes; i++) {
            render_sample_impl<Float, Spectrum>(
                this, scene, sensor, sampler, block, aovs.get(), pos, scale,
                offset, true, stage);

            if (n_passes > 1) {
                sampler->advance(); // Will trigger a kernel launch of size 1
                sampler->schedule_state();
                dr::eval(block->tensor());
            }
        }

        film->put_block(block);

        if (develop)
            result = film->develop();

        if (evaluate)
            dr::eval(develop ? result : block->tensor());

        profiler.host_done();

        if (profile) {
            // The device time requires the kernels to finish
            if (evaluate)
                dr::sync_thread();
            Log(Info, "Rendering finished (%s)", profiler.summary(evaluate));
        }
    }

    return result;
}

MI_VARIANT void SamplingIntegrator<Float, Spectrum>::render_block(const Scene *scene,
                                                                   const Sensor *sensor,
                                                                   Sampler *sampler,
                                                                   ImageBlock *block,
                                                                   Float *aovs,
                                                                   uint32_t sample_count,
                                                                   UInt32 seed,
                                                                   uint32_t block_id,
                                                                   uint32_t block_size) const {

    if constexpr (!dr::is_array_v<Float>) {
        uint32_t pixel_count = block_size * block_size;

        // Avoid overlaps in RNG seeding RNG when a seed is manually specified
        seed += block_id * pixel_count;

        const Film *film = sensor->film();
        Vector2f scale  = 1.f / Vector2f(film->crop_size()),
                 offset = -Vector2f(film->crop_offset()) * scale;

        // Clear block (it's being reused)
        block->clear();

        for (uint32_t i = 0; i < pixel_count && !should_stop(); ++i) {
            sampler->seed(seed + i);

            Point2u pos = dr::morton_decode<Point2u>(i);
            if (dr::any(pos >= block->size()))
                continue;

            Point2f pos_f = Point2f(Point2i(pos) + block->offset());
            for (uint32_t j = 0; j < sample_count && !should_stop(); ++j) {
                render_sample(scene, sensor, sampler, block, aovs, pos_f,
                              scale, offset);
                sampler->advance();
            }
        }
    } else {
        DRJIT_MARK_USED(scene);
        DRJIT_MARK_USED(sensor);
        DRJIT_MARK_USED(sampler);
        DRJIT_MARK_USED(block);
        DRJIT_MARK_USED(aovs);
        DRJIT_MARK_USED(sample_count);
        DRJIT_MARK_USED(seed);
        DRJIT_MARK_USED(block_id);
        DRJIT_MARK_USED(block_size);
        Throw("Not implemented for JIT arrays.");
    }
}

MI_VARIANT void
SamplingIntegrator<Float, Spectrum>::render_sample(const Scene *scene,
                                                   const Sensor *sensor,
                                                   Sampler *sampler,
                                                   ImageBlock *block,
                                                   Float *aovs,
                                                   const Vector2f &pos,
                                                   const Vector2f &scale,
                                                   const Vector2f &offset,
                                                   Mask active) const {
    render_sample_impl<Float, Spectrum>(this, scene, sensor, sampler, block,
                                        aovs, pos, scale, offset, active,
                                        false);
}

template <typename Float, typename Spectrum>
static void
render_sample_impl(const SamplingIntegrator<Float, Spectrum> *integrator,
                   const Scene<Float, Spectrum> *scene,
                   const Sensor<Float, Spectrum> *sensor,
                   Sampler<Float, Spectrum> *sampler,
                   ImageBlock<Float, Spectrum> *block, Float *aovs,
                   const Vector<Float, 2> &pos,
                   const Vector<Float, 2> &scale,
                   const Vector<Float, 2> &offset,
                   dr::mask_t<Float> active, bool stage) {
    MI_IMPORT_TYPES(Film)
    const Film *film = sensor->film();
    const bool box_filter = film->rfilter()->is_box_filter();

    bool jitter = sensor->jitter();
    Vector2f sample_pos   = pos + (jitter ? Vector2f(sampler->next_2d(active))
                                          : Vector2f(.5f)),
             adjusted_pos = dr::fmadd(sample_pos, scale, offset);

    Point2f aperture_sample(.5f);
    if (sensor->needs_aperture_sample())
        aperture_sample = sampler->next_2d(active);

    Float time = sensor->shutter_open();
    if (sensor->shutter_open_time() > 0.f)
        time += sampler->next_1d(active) * sensor->shutter_open_time();

    Float wavelength_sample = 0.f;
    if constexpr (is_spectral_v<Spectrum>)
        wavelength_sample = sampler->next_1d(active);

    auto [ray, ray_weight] = sensor->sample_ray(
        time, wavelength_sample, adjusted_pos, aperture_sample);

    // With N jittered samples per pixel, each ray only needs to filter 1/N
    // of the pixel area, i.e. 1/sqrt(N) of its linear extent
    if (jitter)
        ray.cone = ray.cone.scale(dr::rsqrt((ScalarFloat) sampler->sample_count()));

    // The sample weight (if stored) follows the channels written here
    Float *end = integrator->sample_channels(scene, sensor, sampler, ray,
                                             ray_weight, sensor->medium(),
                                             aovs, active);
    if (film->pixel_weight() == 0.f)
        *end++ = 1.f;
    Assert((size_t) (end - aovs) == block->channel_count());
    DRJIT_MARK_USED(end);

    if constexpr (dr::is_jit_v<Float>) {
        if (stage) {
            bool scheduled = false;
            for (size_t i = 0; i < block->channel_count(); ++i)
                scheduled |= dr::schedule(aovs[i]);
            if (scheduled)
                dr::eval();
        }
    } else {
        DRJIT_MARK_USED(stage);
    }

    // With box filter, ignore random offset to prevent numerical instabilities
    block->put(box_filter ? pos : sample_pos, aovs, active);
}

MI_VARIANT Float *
SamplingIntegrator<Float, Spectrum>::sample_channels(const Scene *scene,
                                                     const Sensor *sensor,
                                                     Sampler *sampler,
                                                     const Ray3f &ray,
                                                     const Spectrum &ray_weight,
                                                     const Medium *medium,
                                                     Float *out,
                                                     Mask active) const {
    auto [spec, valid] = sample(scene, sampler, ray, medium, active);

    const Film *film = sensor->film();
    UnpolarizedSpectrum spec_u = unpolarized_spectrum(ray_weight * spec);
    film->prepare_sample(spec_u, ray.wavelengths, out, valid, active);
    return out + film->base_channels().size();
}

MI_VARIANT std::pair<Spectrum, typename SamplingIntegrator<Float, Spectrum>::Mask>
SamplingIntegrator<Float, Spectrum>::sample(const Scene * /* scene */,
                                            Sampler * /* sampler */,
                                            const Ray3f & /* ray */,
                                            const Medium * /* medium */,
                                            Mask /* active */) const {
    NotImplementedError("sample");
}

// -----------------------------------------------------------------------------

MI_VARIANT MonteCarloIntegrator<Float, Spectrum>::MonteCarloIntegrator(const Properties &props)
    : Base(props) {
    // Longest visualized path depth (``-1 = infinite``). A value of ``1`` will
    // visualize only directly visible light sources. ``2`` will lead to
    // single-bounce (direct-only) illumination, and so on.
    int max_depth = props.get<int>("max_depth", -1);
    if (max_depth < 0 && max_depth != -1)
        Throw("\"max_depth\" must be set to -1 (infinite) or a value >= 0");

    m_max_depth = (uint32_t) max_depth; // This maps -1 to 2^32-1 bounces

    // Depth to begin using russian roulette
    int rr_depth = props.get<int>("rr_depth", 5);
    if (rr_depth <= 0)
        Throw("\"rr_depth\" must be set to a value greater than zero!");

    m_rr_depth = (uint32_t) rr_depth;

    // Limits on the mean channel value of a single path contribution, zero
    // disables them (see clamp_contribution())
    m_clamp_direct = props.get<ScalarFloat>("clamp_direct", 0.f);
    m_clamp_indirect = props.get<ScalarFloat>("clamp_indirect", 0.f);
    if (m_clamp_direct < 0.f || m_clamp_indirect < 0.f)
        Throw("\"clamp_direct\" and \"clamp_indirect\" must be >= 0");
}

MI_VARIANT MonteCarloIntegrator<Float, Spectrum>::~MonteCarloIntegrator() { }

MI_VARIANT Spectrum MonteCarloIntegrator<Float, Spectrum>::clamp_contribution(
    const Spectrum &value, const Mask &direct) const {
    if (m_clamp_direct == 0.f && m_clamp_indirect == 0.f)
        return value;

    ScalarFloat limit_direct   = m_clamp_direct   > 0.f ? m_clamp_direct   : dr::Infinity<ScalarFloat>,
                limit_indirect = m_clamp_indirect > 0.f ? m_clamp_indirect : dr::Infinity<ScalarFloat>;

    UnpolarizedSpectrum u = unpolarized_spectrum(value);
    Float mean  = dr::sum(dr::abs(u)) / (ScalarFloat) dr::size_v<UnpolarizedSpectrum>,
          limit = dr::select(direct, Float(limit_direct), Float(limit_indirect)),
          scale = dr::detach(dr::select(mean > limit, limit / mean, 1.f));

    return dr::select(dr::isfinite(mean), value * scale, dr::zeros<Spectrum>());
}

// -----------------------------------------------------------------------------

MI_VARIANT AdjointIntegrator<Float, Spectrum>::AdjointIntegrator(const Properties &props)
    : Base(props) {

    m_samples_per_pass = props.get<uint32_t>("samples_per_pass", (uint32_t) -1);

    m_rr_depth = props.get<int>("rr_depth", 5);
    if (m_rr_depth <= 0)
        Throw("\"rr_depth\" must be set to a value greater than zero!");

    m_max_depth = props.get<int>("max_depth", -1);
    if (m_max_depth < 0 && m_max_depth != -1)
        Throw("\"max_depth\" must be set to -1 (infinite) or a value >= 0");
}

MI_VARIANT AdjointIntegrator<Float, Spectrum>::~AdjointIntegrator() { }

MI_VARIANT typename AdjointIntegrator<Float, Spectrum>::TensorXf
AdjointIntegrator<Float, Spectrum>::render(Scene *scene,
                                           Sensor *sensor,
                                           UInt32 seed,
                                           uint32_t spp,
                                           bool develop,
                                           bool evaluate,
                                           bool profile) {
    ScopedPhase sp(ProfilerPhase::Render);
    m_stop = false;

    Film *film = sensor->film();
    ScalarVector2u film_size = film->size(),
                   crop_size = film->crop_size();

    // Potentially adjust the number of samples per pixel if spp != 0
    Sampler *sensor_sampler = sensor->sampler();
    if (spp)
        sensor_sampler->set_sample_count(spp);
    spp = sensor_sampler->sample_count();

    // Figure out how to divide up samples into passes, if needed
    uint32_t spp_per_pass = (m_samples_per_pass == (uint32_t) -1)
                                ? spp
                                : std::min(m_samples_per_pass, spp);

    if ((spp % spp_per_pass) != 0)
        Throw("sample_count (%d) must be a multiple of samples_per_pass (%d).",
              spp, spp_per_pass);

    uint32_t n_passes = spp / spp_per_pass;

    size_t samples_per_pass =
        (size_t) film_size.x() * (size_t) film_size.y() * (size_t) spp_per_pass;

    std::vector<std::string> aovs = aov_names(film);
    if (!aovs.empty())
        Throw("AOVs are not supported in the AdjointIntegrator!");
    film->prepare(aovs);

    // Special case: no emitters present in the scene.
    if (unlikely(scene->emitters().empty())) {
        Log(Info, "Rendering finished (no emitters found, returning black image).");
        TensorXf result;
        if (develop) {
            result = film->develop();
            if (evaluate)
                dr::eval(result);
        }
        return result;
    }

    ScalarFloat sample_scale =
        dr::prod(crop_size) / ScalarFloat((size_t) spp * (size_t) dr::prod(film_size));

    TensorXf result;
    if constexpr (!dr::is_jit_v<Float>) {
        size_t n_threads = pool_size();

        Log(Info, "Starting render job (%ux%u, %u sample%s,%s %u thread%s)",
            crop_size.x(), crop_size.y(), spp, spp == 1 ? "" : "s",
            n_passes > 1 ? tfm::format(" %d passes,", n_passes) : "", n_threads,
            n_threads == 1 ? "" : "s");

        if (m_timeout > 0.f)
            Log(Info, "Timeout specified: %.2f seconds.", m_timeout);

        // Split up all samples between threads
        size_t grain_size =
            std::max(samples_per_pass / (4 * n_threads), (size_t) 1);

        std::mutex mutex;
        ref<ProgressReporter> progress = new ProgressReporter("Rendering");

        size_t total_samples = samples_per_pass * n_passes;

        seed *= (uint32_t) (total_samples / grain_size);
        std::atomic<size_t> samples_done(0);

        // Start the render timer (used for timeouts & log messages)
        m_render_timer.reset();

        dr::parallel_for(
            dr::blocked_range<size_t>(0, total_samples, grain_size),
            [&](const dr::blocked_range<size_t> &range) {

                // Fork a non-overlapping sampler for the current worker
                ref<Sampler> sampler = sensor->sampler()->clone();

                ref<ImageBlock> block = film->create_block(
                    ScalarVector2u(0) /* use crop size */,
                    true /* normalize */,
                    false /* border */);

                // Clear block (it's being reused)
                block->clear();

                sampler->seed(seed +
                              (uint32_t) range.begin() / (uint32_t) grain_size);

                size_t ctr = 0;
                for (auto i = range.begin(); i != range.end() && !should_stop(); ++i) {
                    sample(scene, sensor, sampler, block, sample_scale);
                    sampler->advance();

                    ctr++;
                    if (ctr > 10000) {
                        std::lock_guard<std::mutex> lock(mutex);
                        samples_done += ctr;
                        ctr = 0;
                        progress->update(samples_done / (ScalarFloat) total_samples);
                    }
                }
                total_samples += ctr;

                // When all samples are done for this range, commit to the film
                /* locked */ {
                    std::lock_guard<std::mutex> lock(mutex);
                    progress->update(samples_done / (ScalarFloat) total_samples);
                    film->put_block(block);
                }
            }
        );

        if (develop)
            result = film->develop();

        if (profile && !m_stop)
            Log(Info, "Rendering finished (%s render time)",
                util::time_string((float) m_render_timer.value(), true));
    } else {
        if (n_passes > 1 && !evaluate) {
            Log(Warn, "render(): forcing 'evaluate=true' since multi-pass "
                      "rendering was requested.");
            evaluate = true;
        }

        constexpr size_t wavefront_size_limit = 0xffffffffu;
        if (samples_per_pass > wavefront_size_limit) {
            spp_per_pass /=
                (uint32_t)((samples_per_pass + wavefront_size_limit - 1) /
                           wavefront_size_limit);
            n_passes = spp / spp_per_pass;
            samples_per_pass = (size_t) film_size.x() * (size_t) film_size.y() *
                               (size_t) spp_per_pass;

            Log(Warn,
                "The requested rendering task involves %zu Monte Carlo "
                "samples, which exceeds the upper limit of 2^32 = 4294967296 "
                "for this variant. Mitsuba will instead split the rendering "
                "task into %zu smaller passes to avoid exceeding the limits.",
                samples_per_pass, n_passes);
        }

        RenderProfiler<Float> profiler(profile);

        Log(Info, "Starting render job (%ux%u, %u sample%s%s)",
            crop_size.x(), crop_size.y(), spp, spp == 1 ? "" : "s",
            n_passes > 1 ? tfm::format(", %u passes", n_passes) : "");

        // Use a private sampler copy. Seeding the sensor's own sampler would
        // add JIT variables to the scene and force frozen functions to re-record.
        ref<Sampler> sampler = sensor->sampler()->clone();

        // Inform the sampler about the passes (needed in vectorized modes)
        sampler->set_samples_per_wavefront(spp_per_pass);

        // Seed the underlying random number generators, if applicable
        sampler->seed(seed, (uint32_t) samples_per_pass);

        ref<ImageBlock> block = film->create_block(
            ScalarVector2u(0) /* use crop size */,
            true /* normalize */,
            false /* border */);

        // Disable coalescing of atomic writes performed within the ImageBlock
        // (they are highly irregular in any particle tracing-based method)
        block->set_coalesce(false);

        for (size_t i = 0; i < n_passes; i++) {
            sample(scene, sensor, sampler, block, sample_scale);

            if (n_passes > 1) {
                sampler->advance(); // Will trigger a kernel launch of size 1
                sampler->schedule_state();
                dr::eval(block->tensor());
            }
        }

        film->put_block(block);

        if (develop)
            result = film->develop();

        if (evaluate)
            dr::eval(develop ? result : block->tensor());

        profiler.host_done();

        if (profile) {
            // The device time requires the kernels to finish
            if (evaluate)
                dr::sync_thread();
            Log(Info, "Rendering finished (%s)", profiler.summary(evaluate));
        }
    }

    return result;
}

// -----------------------------------------------------------------------------

MI_INSTANTIATE_CLASS(Integrator)
MI_INSTANTIATE_CLASS(SamplingIntegrator)
MI_INSTANTIATE_CLASS(MonteCarloIntegrator)
MI_INSTANTIATE_CLASS(AdjointIntegrator)

NAMESPACE_END(mitsuba)
