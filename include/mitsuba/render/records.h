#pragma once

#include <mitsuba/render/fwd.h>
#include <mitsuba/render/interaction.h>

NAMESPACE_BEGIN(mitsuba)

/**
 * Generic sampling record for positions
 *
 * This sampling record is used to implement techniques that draw a position
 * from a point, line, surface, or volume domain in 3D and furthermore provide
 * auxiliary information about the sample.
 *
 * Apart from returning the position and (optionally) the surface normal, the
 * responsible sampling method must annotate the record with the associated
 * probability density and delta.
 */
template <typename Float_, typename Spectrum_>
struct PositionSample {
    // =============================================================
    // Type declarations
    // =============================================================

    using Float    = Float_;
    using Spectrum = Spectrum_;
    MI_IMPORT_RENDER_BASIC_TYPES()
    using SurfaceInteraction3f = typename RenderAliases::SurfaceInteraction3f;

    // =============================================================

    // =============================================================
    // Fields
    // =============================================================

    /// Sampled position
    Point3f p;

    /// Sampled surface normal (if applicable)
    Normal3f n;

    /**
     * Bound on the rounding error of ``p``, see `Interaction3f.p_err`. Records
     * built from a surface interaction carry the bound along the geometric
     * normal while ``n`` holds the shading normal.
     */
    Float p_err = 0.f;

    /**
     * Optional: 2D sample position associated with the record
     *
     * In some uses of this record, a sampled position may be associated with
     * an important 2D quantity, such as the texture coordinates on a triangle
     * mesh or a position on the aperture of a sensor. When applicable, such
     * positions are stored in the ``uv`` attribute.
     */
    Point2f uv;

    /// Associated time value
    Float time;

    /// Probability density at the sample
    Float pdf;

    /// Set if the sample was drawn from a degenerate (Dirac delta) distribution
    Mask delta;

    /// Primitive index, e.g. the triangle ID (if applicable)
    UInt32 prim_index = 0;

    // =============================================================

    // =============================================================
    // Constructors, methods, etc.
    // =============================================================

    /**
     * Create a position sampling record from a surface intersection
     *
     * This is useful to determine the hypothetical sampling density on a
     * surface after hitting it using standard ray tracing. This happens for
     * instance in path tracing with multiple importance sampling.
     */
    PositionSample(const SurfaceInteraction3f &si)
        : p(si.p), n(si.sh_frame.n), p_err(si.p_err), uv(si.uv),
          time(si.time), pdf(0.f), delta(false), prim_index(si.prim_index) { }

    /// Basic field constructor
    PositionSample(const Point3f &p, const Normal3f &n, const Point2f &uv,
                   Float time, Float pdf, Mask delta, UInt32 prim_index = 0)
        : p(p), n(n), uv(uv), time(time), pdf(pdf), delta(delta),
          prim_index(prim_index) { }

    // =============================================================

    DRJIT_STRUCT(PositionSample, p, n, p_err, uv, time, pdf, delta, prim_index)
};

// -----------------------------------------------------------------------------

/**
 * Record for solid-angle based area sampling techniques
 *
 * This data structure is used in techniques that sample positions relative to
 * a fixed reference position in the scene. For instance, *direct
 * illumination strategies* importance sample the incident radiance
 * received by a given surface location. Mitsuba uses this approach in a wider
 * bidirectional sense: sampling the incident importance due to a sensor also
 * uses the same data structures and strategies, which are referred to as
 * *direct sampling*.
 *
 * This record inherits all fields from `PositionSample3f` and extends it with
 * two useful quantities that are cached so that they don't need to be
 * recomputed: the unit direction and distance from the reference position to
 * the sampled point.
 */
template <typename Float_, typename Spectrum_>
struct DirectionSample : public PositionSample<Float_, Spectrum_> {
    // =============================================================
    // Type declarations
    // =============================================================
    using Float    = Float_;
    using Spectrum = Spectrum_;

    MI_IMPORT_BASE(PositionSample, p, n, p_err, uv, time, pdf, delta, prim_index)
    MI_IMPORT_RENDER_BASIC_TYPES()

    using Interaction3f        = typename RenderAliases::Interaction3f;
    using SurfaceInteraction3f = typename RenderAliases::SurfaceInteraction3f;
    using EmitterPtr           = typename RenderAliases::EmitterPtr;

    // =============================================================

    // =============================================================
    // Fields
    // =============================================================

    /// Unit direction from the reference point to the target shape
    Vector3f d;

    /// Distance from the reference point to the target shape
    Float dist;

    /**
     * Optional: pointer to an associated object
     *
     * In some uses of this record, sampling a position also involves choosing
     * one of several objects (shapes, emitters, ..) on which the position
     * lies. In that case, the ``emitter`` attribute stores a pointer to this
     * object.
     */
    EmitterPtr emitter = nullptr;

    // =============================================================

    // =============================================================
    // Constructors, methods, etc.
    // =============================================================

    /**
     * Create a direct sampling record, which can be used to *query*
     * the density of a surface position with respect to a given reference
     * position.
     *
     * Direction ``d`` is set so that it points from the reference surface to
     * the intersected surface, as required when using e.g. the `Endpoint`
     * interface to compute PDF values.
     *
     * Args:
     *     scene: Pointer to the scene, which is needed to extract information
     *         about the environment emitter (if applicable)
     *
     *     si: Surface interaction
     *
     *     ref: Reference position
     *
     *     ray_mask: Ray-side visibility mask used for the emitter lookup
     *         (see `SurfaceInteraction.emitter`)
     */
    DirectionSample(const Scene<Float, Spectrum> *scene,
                    const SurfaceInteraction3f &si,
                    const Interaction3f &ref,
                    dr::uint32_array_t<Float> ray_mask
                        = (uint32_t) RayMask::Secondary) : Base(si) {
        Vector3f rel = si.p - ref.p;
        dist = dr::norm(rel);
        d = select(si.is_valid(), rel / dist, -si.wi);
        emitter = si.emitter(scene, ray_mask);
    }

    /// Element-by-element constructor
    DirectionSample(const Point3f &p, const Normal3f &n, const Point2f &uv,
                    const Float &time, const Float &pdf, const Mask &delta,
                    const Vector3f &d, const Float &dist, const EmitterPtr &emitter,
                    const UInt32 &prim_index = 0)
        : Base(p, n, uv, time, pdf, delta, prim_index), d(d), dist(dist),
          emitter(emitter) { }

    /// Construct from a position sample
    DirectionSample(const Base &base) : Base(base) { }

    /// Convenience operator for masking
    template <typename Array, drjit::enable_if_mask_t<Array> = 0>
    auto operator[](const Array &array) {
        return drjit::masked(*this, array);
    }

    // =============================================================

    DRJIT_STRUCT(DirectionSample, p, n, p_err, uv, time, pdf, delta, prim_index, d, dist, emitter)
};

// -----------------------------------------------------------------------------

template <typename Float, typename Spectrum>
std::ostream &operator<<(std::ostream &os,
                         const PositionSample<Float, Spectrum> &ps) {
    os << "PositionSample" << type_suffix<Point<Float, 3>>() << "["  << std::endl
       << "  p = " << string::indent(ps.p, 6) << "," << std::endl
       << "  n = " << string::indent(ps.n, 6) << "," << std::endl
       << "  uv = " << string::indent(ps.uv, 7) << "," << std::endl
       << "  time = " << ps.time << "," << std::endl
       << "  pdf = " << ps.pdf << "," << std::endl
       << "  delta = " << ps.delta << "," << std::endl
       << "  prim_index = " << ps.prim_index << std::endl
       <<  "]";
    return os;
}

template <typename Float, typename Spectrum>
std::ostream &operator<<(std::ostream &os,
                         const DirectionSample<Float, Spectrum> &ds) {
    os << "DirectionSample" << type_suffix<Point<Float, 3>>() << "[" << std::endl
       << "  p = " << string::indent(ds.p, 6) << "," << std::endl
       << "  n = " << string::indent(ds.n, 6) << "," << std::endl
       << "  uv = " << string::indent(ds.uv, 7) << "," << std::endl
       << "  time = " << ds.time << "," << std::endl
       << "  pdf = " << ds.pdf << "," << std::endl
       << "  delta = " << ds.delta << "," << std::endl
       << "  prim_index = " << ds.prim_index << "," << std::endl
       << "  emitter = " << string::indent(ds.emitter) << "," << std::endl
       << "  d = " << string::indent(ds.d, 6) << "," << std::endl
       << "  dist = " << ds.dist << std::endl
       << "]";
    return os;
}

NAMESPACE_END(mitsuba)
