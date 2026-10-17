#pragma once

#include <mitsuba/core/object.h>
#include <mitsuba/render/emitter.h>

NAMESPACE_BEGIN(mitsuba)

/**
 * Emitter tree for importance sampling of many emitters
 *
 * This class provides an adaptive importance sampling strategy that organizes
 * emitters of finite extent into a hierarchy following Conty and Kulla (2018).
 *
 * Hierarchy construction leverages the positional, angular, and energy-related
 * bounds that specific emitters expose via `Emitter.bounds()`. Sampling
 * descends from the root to a leaf. At each level, it chooses a child with a
 * probability proportional to an estimate of the child's contribution to the
 * reference point. One key difference to the original paper is that the
 * traversal scheme is based on the average rather than the largest possible
 * node contribution.
 *
 * Infinite emitters are not part of the hierarchy. Sampling first chooses
 * between the hierarchy and the individual infinite emitters. This choice
 * weighs the root of the hierarchy against the irradiance estimate of each
 * infinite emitter (see `EmitterBounds.energy`). The tree has no
 * information about the visibility of infinite emitters, which can be fully
 * occluded in an interior. Their combined weight is therefore limited to that
 * of the root. The sampling weights of the infinite emitters scale their
 * weights after this step. Light portals do not affect the choice.
 *
 * The nodes are stored in an array of 32-byte records (see `Node`). The root
 * occupies the first slot. Every inner node references a group of 8
 * consecutive slots that collapses 3 levels of a binary hierarchy. Unused
 * slots of a group have zero intensity. Every emitter in the tree stores the
 * path to its leaf (see `Emitter.emitter_tree_code()`), which is needed to
 * evaluate the probability of sampling it.
 */
template <typename Float, typename Spectrum>
class MI_EXPORT_LIB EmitterTree final : public Object {
public:
    MI_IMPORT_TYPES(Emitter, EmitterPtr)

    /// Build the tree and assign the emitters' path codes
    EmitterTree(std::vector<ref<Emitter>> &emitters);

    /// See `Scene.sample_emitter_direction()`
    std::pair<DirectionSample3f, Spectrum>
    sample_direction(const Interaction3f &ref, Point2f sample,
                     Mask two_sided, Mask active) const;

    /// See `Scene.pdf_emitter_direction()`
    Float pdf_direction(const Interaction3f &ref, const DirectionSample3f &ds,
                        Mask two_sided, Mask active) const;

    MI_DECLARE_CLASS(EmitterTree)

private:
    /// Packed 32-byte node. See `EmitterTreeCluster.pack()` for details on
    /// the layout.
    using Node = dr::Array<UInt32, 8>;
    using UInt32Buffer = DynamicBuffer<UInt32>;

    /// Selection weights of the tree root and of the infinite emitters
    struct Weights {
        Float tree = 0.f;             ///< Weight of the tree root
        Float total = 0.f;            ///< Sum of all weights
        std::vector<Float> infinite;  ///< Weight of each infinite emitter
    };

    /// Weight of an emitter tree node for a receiver at ``p`` with normal ``n``
    Float node_weight(const Node &node, const Point3f &p,
                      const Normal3f &n, const Mask &two_sided) const;

    /// Selection weights of the tree root and of the infinite emitters
    /// for a receiver at ``p`` with normal ``n``
    Weights weights(const Point3f &p, const Normal3f &n,
                    const Mask &two_sided) const;

    /**
     * Sample an emitter for the receiver at ``ref``
     *
     * Returns the emitter, the reciprocal of its sampling probability, and
     * the sample rescaled for reuse. The emitter is null and the weight is
     * zero when no emitter can contribute.
     */
    std::tuple<EmitterPtr, Float, Float>
    sample_emitter(const Interaction3f &ref, Float sample,
                   const Mask &two_sided, Mask active) const;

    /// Probability that `sample_emitter()` chooses ``emitter`` for the
    /// receiver at ``ref``
    Float pdf_emitter(const Interaction3f &ref, const EmitterPtr &emitter,
                      const Mask &two_sided, Mask active) const;

    /**
     * Descend from the root to a leaf and return the index of its emitter
     *
     * When sampling, ``aux`` is a uniform variate that chooses a child at
     * each level and is then rescaled for reuse. The method multiplies
     * ``value`` by the inverse probability of the sampled path. When
     * replaying, ``aux`` is a path code (see `Emitter.emitter_tree_code()`).
     * The method follows this path and multiplies ``value`` by its
     * probability.
     */
    template <bool Replay>
    UInt32 descend(const Point3f &p, const Normal3f &n, const Mask &two_sided,
                   Float &value, std::conditional_t<Replay, UInt32, Float> &aux,
                   const Mask &active) const;

    /// Packed emitter tree nodes
    UInt32Buffer m_nodes;

    /// Emitter stored in each leaf
    DynamicBuffer<EmitterPtr> m_emitters;

    /// Infinite emitters with nonzero sampling weight
    std::vector<ref<Emitter>> m_infinite_emitters;

    /// Eight floats per infinite emitter. They hold the emission axis, the
    /// irradiance and the sampling weight, padded to a power of two for
    /// packet gathers.
    DynamicBuffer<Float> m_infinite_records;

    // Keep all derived buffers reachable through Scene for dr.freeze().
    MI_DECLARE_TRAVERSE_CB(m_nodes, m_emitters, m_infinite_emitters,
                           m_infinite_records)
};

MI_EXTERN_CLASS(EmitterTree)
NAMESPACE_END(mitsuba)
