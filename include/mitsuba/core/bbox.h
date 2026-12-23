#pragma once

#include <mitsuba/core/vector.h>
#include <mitsuba/core/ray.h>
#include <mitsuba/core/bsphere.h>

NAMESPACE_BEGIN(mitsuba)

/**
 * Generic n-dimensional bounding box data structure
 *
 * Maintains a minimum and maximum position along each dimension and provides
 * various convenience functions for querying and modifying them.
 *
 * This class is parameterized by the underlying point data structure,
 * which permits the use of different scalar types and dimensionalities, e.g.
 *
 * .. code-block:: python
 *
 *    bbox_3d = mi.BoundingBox3f(mi.Point3f(0, 1, 3), mi.Point3f(4, 5, 6))
 *    bbox_2d = mi.ScalarBoundingBox2f(mi.ScalarPoint2f(0, 1),
 *                                     mi.ScalarPoint2f(4, 5))
 *
 * Template Args:
 *     T: The underlying point data type (e.g. ``Point2d``)
 */
template <typename Point_> struct BoundingBox {
    static constexpr size_t Dimension = dr::size_v<Point_>;
    using Point  = Point_;
    using Value  = dr::value_t<Point>;
    using Scalar = dr::scalar_t<Point>;
    using Vector = typename Point::Vector;
    using UInt32 = dr::uint32_array_t<Value>;
    using Mask   = dr::mask_t<Value>;

    /**
     * Create a new invalid bounding box
     *
     * Initializes the components of the minimum and maximum position to
     * :math:`\infty` and :math:`-\infty`, respectively.
     */
    BoundingBox() { reset(); }

    /// Create a collapsed bounding box from a single point
    BoundingBox(const Point &p)
        : min(p), max(p) { }

    /// Create a bounding box from two positions
    BoundingBox(const Point &min, const Point &max)
        : min(min), max(max) { }

    /// Create a bounding box from a smaller type (e.g. vectorized from scalar).
    template <typename PointT>
    BoundingBox(const BoundingBox<PointT> &other)
        : min(other.min), max(other.max) { }

    /// Test for equality against another bounding box
    bool operator==(const BoundingBox &bbox) const {
        return dr::all_nested((min == bbox.min) && (max == bbox.max));
    }

    /// Test for inequality against another bounding box
    bool operator!=(const BoundingBox &bbox) const {
        return dr::any_nested((min != bbox.min) || (max != bbox.max));
    }

    /**
     * Check whether this is a valid bounding box
     *
     * A bounding box ``bbox`` is considered to be valid when
     *
     * .. code-block:: python
     *
     *    bbox.min[i] <= bbox.max[i]
     *
     * holds for each component ``i``.
     */
    Mask valid() const {
        return dr::all(max >= min);
    }

    /// Check whether this bounding box has collapsed to a point, line, or plane
    Mask collapsed() const {
        return dr::any(min == max);
    }

    /// Return the dimension index with the index associated side length
    UInt32 major_axis() const {
        Vector d = max - min;
        UInt32 index = 0;
        Value value = d[0];

        for (uint32_t i = 1; i < Dimension; ++i) {
            auto mask = d[i] > value;
            dr::masked(index, mask) = i;
            dr::masked(value, mask) = d[i];
        }

        return index;
    }

    /// Return the dimension index with the shortest associated side length
    UInt32 minor_axis() const {
        Vector d = max - min;
        UInt32 index(0);
        Value value = d[0];

        for (uint32_t i = 1; i < Dimension; ++i) {
            Mask mask = d[i] < value;
            dr::masked(index, mask) = i;
            dr::masked(value, mask) = d[i];
        }

        return index;
    }

    /// Return the center point
    Point center() const {
        return (max + min) * Scalar(0.5f);
    }

    /**
     * Calculate the bounding box extents
     *
     * Returns:
     *     ``max - min``
     */
    Vector extents() const { return max - min; }

    /// Return the position of a bounding box corner
    Point corner(size_t index) const {
        Point result;
        for (uint32_t i = 0; i < uint32_t(Dimension); ++i)
            result[i] = ((uint32_t) index & (1 << i)) ? max[i] : min[i];
        return result;
    }

    /// Calculate the n-dimensional volume of the bounding box
    Value volume() const { return dr::prod(max - min); }

    /// Calculate the 2-dimensional surface area of a 3D bounding box
    Value surface_area() const {
        if constexpr (Dimension == 3) {
            /// Fast path for n = 3
            Vector d = max - min;
            return dr::sum(dr::shuffle<1, 2, 0>(d) * d) * Scalar(2);
        } else {
            /// Generic case
            Vector d = max - min;

            Value result = Scalar(0);
            for (size_t i = 0; i < Dimension; ++i) {
                Value term = Scalar(1);
                for (size_t j = 0; j < Dimension; ++j) {
                    if (i == j)
                        continue;
                    term *= d[j];
                }
                result += term;
            }
            return result * Scalar(2);
        }
    }

    /**
     * Check whether a point lies *on* or *inside* the bounding box
     *
     * Args:
     *     p: The point to be tested
     *
     * Template Args:
     *     Strict: Set this parameter to ``True`` if the bounding
     *         box boundary should be excluded in the test
     *
     * Note:
     *     In the Python bindings, the 'strict' argument is a normal
     *     function parameter with default value ``False``.
     */
    template <bool Strict = false, typename T, typename Result = dr::mask_t<dr::expr_t<T, Value>>>
    Result contains(const mitsuba::Point<T, Point::Size> &p) const {
        if constexpr (Strict)
            return dr::all((p > min) && (p < max));
        else
            return dr::all((p >= min) && (p <= max));
    }

    /**
     * Check whether a specified bounding box lies *on* or *within*
     * the current bounding box
     *
     * Note that by definition, an 'invalid' bounding box (where
     * ``min`` = :math:`\infty` and ``max`` = :math:`-\infty`) does not cover any
     * space. Hence, this method will always return *true* when given such an
     * argument.
     *
     * Template Args:
     *     Strict: Set this parameter to ``True`` if the bounding
     *         box boundary should be excluded in the test
     *
     * Note:
     *     In the Python bindings, the 'strict' argument is a normal
     *     function parameter with default value ``False``.
     */
    template <bool Strict = false, typename T, typename Result = dr::mask_t<dr::expr_t<T, Value>>>
    Result contains(const BoundingBox<mitsuba::Point<T, Point::Size>> &bbox) const {
        if constexpr (Strict)
            return dr::all((bbox.min > min) && (bbox.max < max));
        else
            return dr::all((bbox.min >= min) && (bbox.max <= max));
    }

    /**
     * Check two axis-aligned bounding boxes for possible overlap.
     *
     * Template Args:
     *     Strict: Set this parameter to ``True`` if the bounding
     *         box boundary should be excluded in the test
     *
     * Returns:
     *     ``True`` If overlap was detected.
     *
     * Note:
     *     In the Python bindings, the 'strict' argument is a normal
     *     function parameter with default value ``False``.
     */
    template <bool Strict = false, typename T, typename Result = dr::mask_t<dr::expr_t<T, Value>>>
    Result overlaps(const BoundingBox<mitsuba::Point<T, Point::Size>> &bbox) const {
        if constexpr (Strict)
            return dr::all((bbox.min < max) && (bbox.max > min));
        else
            return dr::all((bbox.min <= max) && (bbox.max >= min));
    }

    /**
     * Calculate the shortest squared distance between
     * the axis-aligned bounding box and the point ``p``.
     */
    template <typename T, typename Result = dr::expr_t<T, Value>>
    Result squared_distance(const mitsuba::Point<T, Point::Size> &p) const {
        return dr::squared_norm(((min - p) & (p < min)) + ((p - max) & (p > max)));
    }

    /**
     * Calculate the shortest squared distance between
     * the axis-aligned bounding box and ``bbox``.
     */
    template <typename T, typename Result = dr::expr_t<T, Value>>
    Result squared_distance(const BoundingBox<mitsuba::Point<T, Point::Size>> &bbox) const {
        return dr::squared_norm(((min - bbox.max) & (bbox.max < min)) +
                                ((bbox.min - max) & (bbox.min > max)));
    }

    /**
     * Calculate the shortest distance between
     * the axis-aligned bounding box and the point ``p``.
     */
    template <typename T, typename Result = dr::expr_t<T, Value>>
    Result distance(const mitsuba::Point<T, Point::Size> &p) const {
        return dr::sqrt(squared_distance(p));
    }

    /**
     * Calculate the shortest distance between
     * the axis-aligned bounding box and ``bbox``.
     */
    template <typename T, typename Result = dr::expr_t<T, Value>>
    Result distance(const BoundingBox<mitsuba::Point<T, Point::Size>> &bbox) const {
        return dr::sqrt(squared_distance(bbox));
    }

    /**
     * Mark the bounding box as invalid.
     *
     * This operation sets the components of the minimum
     * and maximum position to :math:`\infty` and :math:`-\infty`,
     * respectively.
     */
    void reset() {
        min =  dr::Infinity<Value>;
        max = -dr::Infinity<Value>;
    }

    /// Clip this bounding box to another bounding box
    template <typename T>
    void clip(const BoundingBox<mitsuba::Point<T, Point::Size>> &bbox) {
        min = dr::maximum(min, bbox.min);
        max = dr::minimum(max, bbox.max);
    }

    /// Expand the bounding box to contain another point
    template <typename T>
    void expand(const mitsuba::Point<T, Point::Size> &p) {
        min = dr::minimum(min, p);
        max = dr::maximum(max, p);
    }

    /// Expand the bounding box to contain another bounding box
    template <typename T>
    void expand(const BoundingBox<mitsuba::Point<T, Point::Size>> &bbox) {
        min = dr::minimum(min, bbox.min);
        max = dr::maximum(max, bbox.max);
    }

    /// Merge two bounding boxes
    static BoundingBox merge(const BoundingBox &bbox1, const BoundingBox &bbox2) {
        return BoundingBox(
            dr::minimum(bbox1.min, bbox2.min),
            dr::maximum(bbox1.max, bbox2.max)
        );
    }

    /**
     * Check if a ray intersects a bounding box
     *
     * Note that this function ignores the ``maxt`` value
     * associated with the ray.
     */
    template <typename Ray>
    MI_INLINE auto ray_intersect(const Ray &ray) const {
        using Float  = typename Ray::Float;
        using Vector = typename Ray::Vector;

        /**
            An Efficient and Robust Ray–Box Intersection Algorithm.
            Amy Williams et al. 2004.
        */

        // Ensure that the ray either has a nonzero slope on each axis
        auto active = dr::any(ray.d != dr::zeros<Vector>());

        Vector d_rcp = dr::rcp(ray.d);

        Vector t_min = (dr::select(d_rcp >= 0, min, max) - ray.o) * d_rcp,
               t_max = (dr::select(d_rcp >= 0, max, min) - ray.o) * d_rcp;

        // Nan-safe minimum/maximum
        auto maximum_safe = [&](Float a, Float b){
            return dr::select(a > b || !dr::isfinite(b), a, b);
        };

        auto minimum_safe = [&](Float a, Float b){
            return dr::select(a < b || !dr::isfinite(b), a, b);
        };

        active = active && !((t_min.x() > t_max.y()) || (t_min.y() > t_max.x()));

        t_min.x() = maximum_safe(t_min.x(), t_min.y());
        t_max.x() = minimum_safe(t_max.x(), t_max.y());

        active = active && !((t_min.x() > t_max.z()) || (t_min.z() > t_max.x()));

        t_min.x() = maximum_safe(t_min.x(), t_min.z());
        t_max.x() = minimum_safe(t_max.x(), t_max.z());

        return std::make_tuple(active, t_min.x(), t_max.x());
    }

    /// Create a bounding sphere, which contains the axis-aligned box
    BoundingSphere<Point> bounding_sphere() const {
        Point c = center();
        return { c, dr::norm(c - max) };
    }

    Point min; ///< Component-wise minimum
    Point max; ///< Component-wise maximum

    DRJIT_TRAVERSE(BoundingBox, min, max);
};

/// Compute the bounding box of an interleaved position buffer in host memory.
///
/// ``ptr`` is interleaved with ``Stride`` scalars per element and the position
/// at offsets 0, 1, 2.
///
/// If ``RadiusOffset`` >= 0, each point is grown by the scalar at that offset.
/// This is used by the curve shapes which pass curve control points to this
/// function.
///
/// An empty buffer produces an invalid bounding box.
template <typename Type, uint32_t Stride, int RadiusOffset = -1,
          typename Value>
BoundingBox<Type> reduce_bbox_host(const Value *ptr, uint32_t count) {
    BoundingBox<Type> bbox;

    for (uint32_t i = 0; i < count; ++i) {
        const Value *p = ptr + (size_t) i * Stride;
        if constexpr (RadiusOffset >= 0) {
            Value r = p[RadiusOffset];
            bbox.expand(Type(p[0] - r, p[1] - r, p[2] - r));
            bbox.expand(Type(p[0] + r, p[1] + r, p[2] + r));
        } else {
            bbox.expand(Type(p[0], p[1], p[2]));
        }
    }

    return bbox;
}

/// Compute the bounding box of an interleaved position buffer.
///
/// This is the counterpart of `reduce_bbox_host()` for data that already
/// resides in a Dr.Jit array. In JIT variants, the reduction runs on the
/// device.
template <typename Type, uint32_t Stride, int RadiusOffset = -1,
          typename StoredFloat>
BoundingBox<Type> reduce_bbox(const StoredFloat &data, uint32_t count) {
    BoundingBox<Type> bbox;
    if (count == 0)
        return bbox;

    if constexpr (dr::is_jit_v<StoredFloat>) {
        using DetachedFloat = dr::detached_t<StoredFloat>;
        using Value  = dr::scalar_t<DetachedFloat>;
        using UInt32 = dr::uint32_array_t<DetachedFloat>;
        using Mask   = dr::mask_t<DetachedFloat>;
        using Vec    = dr::Array<DetachedFloat, 3>;

        DetachedFloat data_d = dr::detach<false>(data);
        UInt32 base = dr::arange<UInt32>(count) * Stride;
        Vec pos(dr::gather<DetachedFloat>(data_d, base + 0u),
                dr::gather<DetachedFloat>(data_d, base + 1u),
                dr::gather<DetachedFloat>(data_d, base + 2u));

        Vec lo = pos, hi = pos;
        if constexpr (RadiusOffset >= 0) {
            DetachedFloat r =
                dr::gather<DetachedFloat>(data_d, base + (uint32_t) RadiusOffset);
            lo = pos - r;
            hi = pos + r;
        }

        // Reduce both corners with Min (negating hi) to stay in a single JIT kernel
        constexpr Value inf = dr::Infinity<Value>;
        Value init[6] = { inf, inf, inf, inf, inf, inf };
        DetachedFloat bounds = dr::load<DetachedFloat>(init, 6);

        Mask active = true;
        for (uint32_t i = 0; i < 3; ++i) {
            dr::scatter_reduce(ReduceOp::Min, bounds, lo[i], UInt32(i), active,
                               ReduceMode::Local);
            dr::scatter_reduce(ReduceOp::Min, bounds, -hi[i], UInt32(i + 3),
                               active, ReduceMode::Local);
        }

        DetachedFloat corners = dr::migrate(bounds, JitBackend::None);
        dr::sync_thread();

        const Value *c = corners.data();
        bbox.min = Type(c[0], c[1], c[2]);
        bbox.max = Type(-c[3], -c[4], -c[5]);
    } else {
        bbox = reduce_bbox_host<Type, Stride, RadiusOffset>(data.data(), count);
    }

    return bbox;
}

/// Print a string representation of the bounding box
template <typename Stream, typename Point>
Stream &operator<<(Stream &os, const BoundingBox<Point> &bbox) {
    os << "BoundingBox" << type_suffix<Point>();
    if (dr::all(!bbox.valid()))
        os << "[invalid]";
    else
        os << "[" << std::endl
           << "  min = " << bbox.min << "," << std::endl
           << "  max = " << bbox.max << std::endl
           << "]";
    return os;
}

NAMESPACE_END(mitsuba)
