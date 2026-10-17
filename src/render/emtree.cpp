#include <mitsuba/render/emtree.h>
#include <numeric>

NAMESPACE_BEGIN(mitsuba)

NAMESPACE_BEGIN(detail)

/// Number of children per inner node
constexpr uint32_t EmitterTreeArity = 8;

/// Number of binary levels that an inner node collapses
constexpr uint32_t EmitterTreeBits = 3;

// The following constants describe the ``child`` field of a node (see
// `EmitterTreeCluster.pack()`)

/// The node is a leaf
constexpr uint32_t EmitterTreeLeafFlag = 0x80000000u;

/// Index of the first child slot, or of the emitter for a leaf
constexpr uint32_t EmitterTreeIndexMask = 0x3fffffffu;

/**
 * Error bound of a unit vector whose components are rounded to signed bytes,
 * i.e., to multiples of 1/127
 *
 * Rounding moves each component by at most 0.5/127 and the vector by at most
 * e = sqrt(3) * 0.5/127 ~= 0.00682. The length of the result lies in
 * [1-e, 1+e], and its direction deviates by at most asin(e) ~= e radians.
 */
constexpr float EmitterTreeAxisError = 0.00682f;

/// Scale that decodes q = 255 * sin(theta/2) as cos(theta) = 1 - scale * q^2
constexpr float EmitterTreeCosScale = 2.f / (255.f * 255.f);

/**
 * Bounds and intensity of a set of emitters during tree construction
 *
 * The builder describes each emitter and each cluster of emitters by a
 * bounding box, an orientation cone and an emission angle as in Conty and
 * Kulla (2018), and the total intensity, which plays the role of the energy
 * E of the paper. `pack()` quantizes these values into the 32-byte node
 * record that `EmitterTree.node_weight()` decodes during traversal.
 */
template <typename Value> struct EmitterTreeCluster {
    using Vector3 = Vector<Value, 3>;
    using Point3 = Point<Value, 3>;
    using BoundingBox3 = BoundingBox<Point3>;

    BoundingBox3 bbox;   ///< Union of the primitives' spatial bounds
    Vector3 axis;        ///< Unit axis of the cone enclosing the primitives' orientations
    Value theta_o,       ///< Half-angle of the orientation cone, in radians
          theta_e,       ///< Largest emission half-angle about a primitive's orientation
          intensity;     ///< Sum of the primitives' intensities, with sampling weights
    Value flux;          ///< Sum of the primitives' intensities times `m_omega()`

    /// Union of two clusters, with the cone union of Conty and Kulla (Alg. 1)
    static EmitterTreeCluster merge(const EmitterTreeCluster &a_,
                                    const EmitterTreeCluster &b_) {
        const EmitterTreeCluster *a = &a_, *b = &b_;
        if (b->theta_o > a->theta_o)
            std::swap(a, b);

        EmitterTreeCluster r;
        r.bbox = a->bbox;
        r.bbox.expand(b->bbox);
        r.intensity = a->intensity + b->intensity;
        r.theta_e = dr::maximum(a->theta_e, b->theta_e);
        r.flux = a->flux + b->flux;

        Value cos_d = dr::clip(dr::dot(a->axis, b->axis), -1.f, 1.f),
              theta_d = dr::acos(cos_d);

        // The wider cone already contains the other one
        if (theta_d + b->theta_o <= a->theta_o) {
            r.axis = a->axis;
            r.theta_o = a->theta_o;
            return r;
        }

        Value theta_o = 0.5f * (a->theta_o + theta_d + b->theta_o);
        if (theta_o >= dr::Pi<Value>) {
            r.axis = a->axis;
            r.theta_o = dr::Pi<Value>;
            return r;
        }

        // Rotate the wider cone's axis toward the other one
        Vector3 perp = b->axis - cos_d * a->axis;
        Value len = dr::norm(perp);
        if (len > 0.f)
            perp /= len;
        else
            perp = coordinate_system(a->axis).first;
        Value theta_r = theta_o - a->theta_o;
        r.axis = dr::normalize(a->axis * dr::cos(theta_r) + perp * dr::sin(theta_r));
        r.theta_o = theta_o;
        return r;
    }

    /**
     * Cost of the cluster in the surface area orientation heuristic (Conty
     * and Kulla, Eq. 2)
     *
     * The cost is the product of the intensity, the spatial measure, and the
     * angular measure M_Omega (Eq. 1). The spatial measure is the area of
     * the bounding sphere instead of the bounding box, as the latter is zero
     * for point emitters along a coordinate axis. It also skips the
     * normalization, as the split criterion is invariant to it.
     */
    Value cost() const {
        Value r2 = 0.25f * dr::squared_norm(bbox.extents());
        return 4.f * dr::Pi<Value> * r2 * m_omega(theta_o, theta_e) * intensity;
    }

    /// Angular measure M_Omega (Conty and Kulla, Eq. 1). This is the integral
    /// of the cone falloff of `node_weight()` over the sphere of directions.
    /// Its product with the intensity is the flux.
    static Value m_omega(Value theta_o, Value theta_e) {
        Value theta_w = dr::minimum(theta_o + theta_e, dr::Pi<Value>),
              sin_o = dr::sin(theta_o), cos_o = dr::cos(theta_o);
        return 2.f * dr::Pi<Value> * (1.f - cos_o) +
               0.5f * dr::Pi<Value> *
                   (2.f * theta_w * sin_o - dr::cos(theta_o - 2.f * theta_w) -
                    2.f * theta_o * sin_o + cos_o);
    }

    /// Limit theta_e to pi/2, where the cone falloff of `node_weight()`
    /// reaches zero, and add the excess to theta_o. Returns the resulting
    /// pair (theta_o, theta_e).
    static std::pair<Value, Value> packed_angles(Value theta_o, Value theta_e) {
        Value theta_e_ = dr::minimum(theta_e, 0.5f * dr::Pi<Value>);
        return { dr::minimum(theta_o + (theta_e - theta_e_), dr::Pi<Value>),
                 theta_e_ };
    }

    static uint32_t float_bits(Value f) {
        return dr::memcpy_cast<uint32_t>((float) f);
    }

    /**
     * Write the cluster as a 32-byte node record with the following layout
     *
     *     struct Node {
     *         float center[3];  // Bounding box center
     *         float radius;     // Bounding sphere radius (at least Epsilon)
     *         float intensity;  // Flux divided by the angular measure
     *         int8_t axis[3];   // Orientation axis (XYZ as signed bytes)
     *         uint8_t sin_w;    // sin(theta_w / 2) (as unsigned byte)
     *         half omc_o;       // 1 - cos(theta_o)
     *         half sin_o;       // sin(theta_o)
     *         uint32_t child;   // Leaf flag and index of the first child
     *                           // slot, or of the emitter for a leaf
     *     };
     *
     * ``intensity`` is the flux of the emitters divided by the angular
     * measure of the node's cone (see `m_omega()`). A leaf thus stores the
     * intensity of its emitter, while an inner node with a wider cone stores
     * less than the sum of its emitters' intensities that Conty and Kulla
     * use.
     *
     * ``theta_w = min(theta_o + theta_e, pi)`` is the outer angle of the
     * emission cone. The angles are rounded outward, which widens the cones.
     * The axis is rounded to the nearest representable direction, and
     * ``theta_o`` grows by the resulting direction error.
     */
    void pack(uint32_t *n, uint32_t child) const {
        auto unorm8 = [](Value f) {
            return (uint32_t) dr::ceil(dr::clip(f, 0.f, 1.f) * 255.f);
        };
        auto snorm8 = [](Value f) {
            return (uint32_t) (uint8_t) (int8_t) dr::round(dr::clip(f, -1.f, 1.f) * 127.f);
        };
        auto fp16_up = [](Value f) {
            dr::half h((float) f);
            if ((float) h < f)
                h = dr::half::from_binary(h.value + 1);
            return (uint32_t) h.value;
        };

        if ((child & ~EmitterTreeLeafFlag) > EmitterTreeIndexMask)
            Throw("Emitter tree: too many primitives or nodes for the 30-bit index");

        Point3 center = bbox.center();
        // node_weight() divides by max(distance, radius), which requires a
        // positive radius
        Value radius = dr::maximum(0.5f * dr::norm(bbox.extents()),
                                   dr::Epsilon<Value>);

        auto [theta_o_, theta_e_] = packed_angles(theta_o, theta_e);
        // Fall back to the summed intensity for nodes that only contain
        // collimated emitters, which have a zero angular measure and no flux
        Value mean_intensity =
            flux > 0.f ? flux / m_omega(theta_o_, theta_e_) : intensity;
        theta_o_ = dr::minimum(theta_o_ + EmitterTreeAxisError, dr::Pi<Value>);

        // Store 1 - cos(theta_o) instead of cos(theta_o), which gives better
        // FP16 resolution for narrow cones, and round up to widen the cone.
        uint32_t omc_o = fp16_up(2.f * dr::square(dr::sin(0.5f * theta_o_)));

        // Derive theta_w and the sine from the rounded value for consistency
        Value cos_o = 1.f - (float) dr::half::from_binary((uint16_t) omc_o);
        Value theta_w = dr::minimum(dr::acos(cos_o) + theta_e_, dr::Pi<Value>);
        uint32_t sin_o = fp16_up(dr::safe_sqrt(1.f - dr::square(cos_o)));

        n[0] = float_bits(center.x());
        n[1] = float_bits(center.y());
        n[2] = float_bits(center.z());
        n[3] = float_bits(radius);
        n[4] = float_bits(mean_intensity);
        n[5] =  snorm8(axis.x()) |
               (snorm8(axis.y()) << 8) |
               (snorm8(axis.z()) << 16) |
               (unorm8(dr::sin(0.5f * theta_w)) << 24);
        n[6] = omc_o | (sin_o << 16);
        n[7] = child;
    }
};

/**
 * Build a binary hierarchy with the surface area orientation heuristic, then
 * collapse it into groups of `EmitterTreeArity` children for traversal. Each
 * binary split sorts the primitives along every axis and evaluates every
 * split position.
 */
template <typename Value> struct EmitterTreeBuilder {
    using Cluster = EmitterTreeCluster<Value>;
    using Vector3 = typename Cluster::Vector3;
    using BoundingBox3 = typename Cluster::BoundingBox3;

    std::vector<Cluster> prims;   ///< Bounds of each primitive, in original order
    std::vector<uint32_t> order;  ///< Permutation of the primitives, partitioned by the splits
    std::vector<Cluster> suffix;  ///< Scratch space of `split()`
    std::vector<uint32_t> nodes;  ///< Output node records, eight words per slot
    std::vector<uint32_t> codes;  ///< Output root-to-leaf path code of each primitive

    /**
     * Maximum depth of the binary tree. Collapsing 3 levels at a time gives
     * at most 10 levels in the 8-ary tree. Their path code takes 30 bits
     * plus the marker bit (see `Emitter.emitter_tree_code()`).
     */
    static constexpr uint32_t MaxDepth = 30;

    /// Node of the binary tree that the splits produce
    struct BinaryNode {
        Cluster cluster;     ///< Bounds and intensity of the entire subtree
        uint32_t left = 0,   ///< Left child in `binary`, or zero for a leaf
                 right = 0;  ///< Right child in `binary`, or zero for a leaf
        uint32_t prim = 0;   ///< Original primitive index, only meaningful for leaves
    };
    std::vector<BinaryNode> binary;  ///< Temporary hierarchy, with its root at index zero

    /// Sort `order` over [begin, end) by box center along an axis, with ties
    /// broken by primitive index
    void sort(uint32_t begin, uint32_t end, int axis) {
        std::sort(order.begin() + begin, order.begin() + end,
                  [&](uint32_t a, uint32_t b) {
                      Value ca = prims[a].bbox.center()[axis],
                            cb = prims[b].bbox.center()[axis];
                      return ca < cb || (ca == cb && a < b);
                  });
    }

    /// Sort the range along the best split axis and return the split position
    uint32_t split(uint32_t begin, uint32_t end, uint32_t depth) {
        uint32_t n = end - begin;

        // Bounding box of the primitive centers
        BoundingBox3 cb;
        for (uint32_t i = begin; i < end; ++i)
            cb.expand(prims[order[i]].bbox.center());
        Vector3 extents = cb.extents();

        int best_axis = -1;
        uint32_t best_pos = 0;
        Value best_cost = dr::Infinity<Value>;

        // The heuristic can produce very unbalanced trees, but path codes
        // limit the depth to MaxDepth. A balanced subtree over n primitives
        // needs ceil(log2 n) levels. Switch to median splits once only that
        // many levels remain.
        uint32_t log2_n = 32 - dr::lzcnt(n - 1);
        bool use_heuristic = depth + log2_n < MaxDepth;

        for (int axis = 0; axis < 3 && use_heuristic; ++axis) {
            if (extents[axis] <= 0.f)
                continue;
            sort(begin, end, axis);

            // suffix[i] bounds the primitives at positions [i, n)
            suffix[n - 1] = prims[order[end - 1]];
            for (uint32_t i = n - 1; i-- > 1;)
                suffix[i] = Cluster::merge(suffix[i + 1], prims[order[begin + i]]);

            // The factor K_r of Eq. 2 penalizes splits along short axes of
            // the cluster
            Value k_r = dr::max(extents) / extents[axis];

            // Evaluate every split position i. 'prefix' bounds the
            // primitives at positions [0, i).
            Cluster prefix = prims[order[begin]];
            for (uint32_t i = 1; i < n; ++i) {
                Value cost = k_r * (prefix.cost() + suffix[i].cost());
                if (cost < best_cost) {
                    best_cost = cost;
                    best_axis = axis;
                    best_pos = i;
                }
                prefix = Cluster::merge(prefix, prims[order[begin + i]]);
            }
        }

        // Use a median split along the longest axis if the heuristic was
        // skipped or did not find a split (e.g., coinciding centers)
        if (best_axis < 0) {
            best_axis = extents.x() >= extents.y()
                            ? (extents.x() >= extents.z() ? 0 : 2)
                            : (extents.y() >= extents.z() ? 1 : 2);
            best_pos = n / 2;
        }

        sort(begin, end, best_axis);
        return begin + best_pos;
    }

    /// Build the binary subtree over the positions [begin, end) of `order`
    /// and return its index in `binary`
    uint32_t build_binary(uint32_t begin, uint32_t end, uint32_t depth) {
        uint32_t index = (uint32_t) binary.size();
        binary.emplace_back();
        if (end - begin == 1) {
            uint32_t prim = order[begin];
            binary[index].cluster = prims[prim];
            binary[index].prim = prim;
            return index;
        }
        uint32_t mid = split(begin, end, depth);
        uint32_t left = build_binary(begin, mid, depth + 1),
                 right = build_binary(mid, end, depth + 1);
        binary[index].left = left;
        binary[index].right = right;
        binary[index].cluster = Cluster::merge(binary[left].cluster,
                                               binary[right].cluster);
        return index;
    }

    /// Collect the descendants ``depth`` levels below ``index``, along with
    /// leaves above that level
    void collect(uint32_t index, uint32_t depth, std::vector<uint32_t> &out) {
        const BinaryNode &b = binary[index];
        if (b.left == 0 || depth == 0) {
            out.push_back(index);
        } else {
            collect(b.left, depth - 1, out);
            collect(b.right, depth - 1, out);
        }
    }

    /**
     * Write the group of up to 8 children of the binary node ``index`` and
     * return its first slot. ``depth`` is the number of groups above this
     * one, and ``code`` holds the path from the root to ``index``.
     */
    uint32_t emit(uint32_t index, uint32_t depth, uint32_t code) {
        std::vector<uint32_t> children;
        collect(index, EmitterTreeBits, children);

        uint32_t base = (uint32_t) (nodes.size() / 8);
        nodes.resize(nodes.size() + 8 * (size_t) EmitterTreeArity);
        for (uint32_t i = 0; i < EmitterTreeArity; ++i) {
            if (i >= children.size()) {
                // Empty slots have zero intensity and a radius that keeps
                // node_weight() finite
                nodes[8 * (size_t) (base + i) + 3] = Cluster::float_bits(dr::Epsilon<Value>);
                continue;
            }
            const BinaryNode &b = binary[children[i]];
            // Store the choice at the root in the lowest bits, which
            // pdf_emitter() reads first
            uint32_t child_code = code | (i << (depth * EmitterTreeBits)), child;
            if (b.left == 0) {
                // Set a bit above the last choice. A valid code is then
                // never zero, even when every choice is child 0.
                codes[b.prim] = child_code | (1u << ((depth + 1) * EmitterTreeBits));
                child = EmitterTreeLeafFlag | b.prim;
            } else {
                child = emit(children[i], depth + 1, child_code);
            }
            b.cluster.pack(nodes.data() + 8 * (size_t) (base + i), child);
        }
        return base;
    }
};

NAMESPACE_END(detail)

MI_VARIANT EmitterTree<Float, Spectrum>::EmitterTree(
    std::vector<ref<Emitter>> &emitters) {
    constexpr uint32_t Arity = detail::EmitterTreeArity;

    detail::EmitterTreeBuilder<ScalarFloat> builder;
    std::vector<ScalarFloat> records;

    // Emitters of finite extent, in the order of the leaf indices
    std::vector<Emitter *> finite;

    for (Emitter *e : emitters) {
        ScalarFloat weight = e->sampling_weight();
        if (weight == 0.f)
            continue;

        EmitterBounds eb = e->bounds();
        if (has_flag(e->flags(), EmitterFlags::Infinite)) {
            records.insert(records.end(), { eb.axis.x(), eb.axis.y(), eb.axis.z(),
                                            eb.energy, weight, 0.f, 0.f, 0.f });
            m_infinite_emitters.push_back(e);
        } else {
            using Cluster = detail::EmitterTreeCluster<ScalarFloat>;
            ScalarFloat intensity = eb.energy * weight;
            auto [theta_o, theta_e] = Cluster::packed_angles(eb.theta_o, eb.theta_e);
            builder.prims.push_back(
                { eb.bbox, eb.axis, eb.theta_o, eb.theta_e, intensity,
                  intensity * Cluster::m_omega(theta_o, theta_e) });
            finite.push_back(e);
        }
    }

    size_t n = finite.size();
    if (n < 2)
        Throw("Emitter tree: requires at least two finite emitters");

    builder.order.resize(n);
    std::iota(builder.order.begin(), builder.order.end(), 0);
    builder.codes.assign(n, 0);
    builder.suffix.resize(n);

    // The root occupies slot 0. The other 7 slots of the first group stay
    // empty, which lets every group of children start at a multiple of 8.
    builder.nodes.resize(8 * (size_t) Arity, 0);
    uint32_t root = builder.build_binary(0, (uint32_t) n, 0);
    // emit() can reallocate the node buffer and must run before nodes.data()
    uint32_t root_child = builder.emit(root, 0, 0);
    builder.binary[root].cluster.pack(builder.nodes.data(), root_child);

    for (size_t i = 0; i < n; ++i)
        finite[i]->m_emitter_tree_code = builder.codes[i];

    m_nodes = dr::load<UInt32Buffer>(builder.nodes.data(), builder.nodes.size());
    m_emitters = dr::load<DynamicBuffer<EmitterPtr>>(finite.data(), n);

    if (!m_infinite_emitters.empty())
        m_infinite_records = dr::load<DynamicBuffer<Float>>(records.data(),
                                                            records.size());

    Log(Debug, "Built an emitter tree over %zu emitters (%zu infinite emitters)",
        n, m_infinite_emitters.size());
}

MI_VARIANT Float EmitterTree<Float, Spectrum>::node_weight(
    const Node &node, const Point3f &p, const Normal3f &n,
    const Mask &two_sided) const {
    // The weight estimates the unoccluded contribution of the emitters in
    // the node, which are assumed to fill its bounding sphere uniformly.
    //
    //     weight = intensity * mean(falloff) * mean(cos_i / dist^2)
    //
    // 'falloff' is the cosine profile of the emission cone, and 'cos_i' and
    // 'dist' are the cosine at the receiver and the distance to the emitter.
    // Both means are over the emitter positions in the sphere. Conty and
    // Kulla (Eq. 3) instead use the largest possible value of both cosines
    // and the distance to the center.

    // Decode the record written by EmitterTreeCluster::pack()
    auto as_float = [](const UInt32 &w) {
        return Float(dr::reinterpret_array<Float32>(w));
    };
    auto fp16 = [](const UInt32 &w) {
        return Float(dr::reinterpret_array<Float16>(UInt16(w)));
    };
    auto int8 = [](const UInt32 &w) { return Float(Int8(w)); };

    Point3f center(as_float(node[0]), as_float(node[1]), as_float(node[2]));
    Float radius = as_float(node[3]), intensity = as_float(node[4]),
          cos_o = 1.f - fp16(node[6]), sin_o = fp16(node[6] >> 16),
          cos_w = dr::fnmadd(dr::square(Float(node[5] >> 24)),
                             detail::EmitterTreeCosScale, 1.f),
          sin_w = dr::sqrt(dr::fnmadd(cos_w, cos_w, 1.f));
    Vector3f axis(int8(node[5]), int8(node[5] >> 8), int8(node[5] >> 16));

    // Distance to the center, with receivers inside the sphere using its
    // radius instead
    Vector3f v = center - p;
    Float d2 = dr::squared_norm(v), r2 = dr::square(radius),
          m2 = dr::fmax(d2, r2), inv_d = dr::rsqrt(m2),
          inv_d2 = dr::square(inv_d);

    // Half-angle theta_u of the cone that contains the sphere as seen from
    // the receiver (pi/2 for a receiver inside the sphere)
    Float sin_u = radius * inv_d, sin_u2 = r2 * inv_d2,
          cos_u = dr::sqrt(m2 - r2) * inv_d;

    // Falloff term. It depends on the angle theta_t between the axis and
    // the direction to the receiver. The axis is stored as signed bytes,
    // and its decoded length is 127 up to a relative error of 'eps'.
    // Normalize by the bound that gives the larger cos_t, as theta_t must
    // not be overestimated.
    constexpr float eps = detail::EmitterTreeAxisError,
                    scale_hi = -1.f / (127.f * (1.f - eps)),
                    scale_lo = -1.f / (127.f * (1.f + eps));
    Float dot = dr::dot(axis, v),
          scale = dr::select(dot < 0.f, Float(scale_hi), Float(scale_lo)),
          cos_t = dr::fmin(dot * inv_d * scale, 1.f),
          sin_t = dr::sqrt(dr::fnmadd(cos_t, cos_t, 1.f));

    // The emitters can lie anywhere in the sphere, and the direction to the
    // receiver is therefore only known up to theta_u. The emission angle
    // lies in a band from a = max(theta_t - theta_u, 0) to
    // b = min(theta_t + theta_u, pi). The band covers all angles for a
    // receiver inside the sphere.
    Float tc = cos_t * cos_u, ts = sin_t * sin_u,
          sin_a = dr::fmsub(sin_t, cos_u, cos_t * sin_u),
          sin_b = dr::fmadd(sin_t, cos_u, cos_t * sin_u);
    Mask inside = d2 <= r2;
    Float cos_a = dr::select(inside || sin_a <= 0.f, 1.f, tc + ts),
          cos_b = dr::select(inside || sin_b <= 0.f, -1.f, tc - ts);

    // The falloff is 1 up to theta_o, then cos(theta - theta_o) up to
    // theta_w, and 0 beyond. The cosine part of the band extends from
    // theta_1 = max(theta_o, a) to theta_2 = min(theta_w, b), and 'f_1' and
    // 'f_2' are the falloff at these angles. 'sin_a' and 'sin_b' are only
    // used where a and b are not clipped.
    Mask o_lo = cos_o > cos_a, w_hi = cos_w < cos_b;
    Float cos_1 = dr::select(o_lo, cos_a, cos_o),
          sin_1 = dr::select(o_lo, sin_a, sin_o),
          cos_2 = dr::select(w_hi, cos_b, cos_w),
          sin_2 = dr::select(w_hi, sin_b, sin_w),
          f_1 = dr::fmadd(cos_1, cos_o, sin_1 * sin_o),
          f_2 = dr::fmadd(cos_2, cos_o, sin_2 * sin_o);

    // Average the falloff over the band, uniformly in the cosine of the
    // angle. The part within the orientation cone is exact, and the cosine
    // part uses the trapezoid rule. The constant 1e-4 regularizes the
    // division so that a band of zero width yields the falloff at 'a'.
    Float inner_part = dr::fmadd(f_1, 1e-4f, cos_a - dr::fmax(cos_1, cos_b)),
          middle_width = .5f * dr::fmax(cos_1 - cos_2, 0.f),
          falloff = dr::fmadd(middle_width, f_1 + f_2, inner_part) /
                    ((cos_a - cos_b) + 1e-4f);

    // No emitter reaches the receiver if the band begins beyond theta_w
    Mask emits = cos_a >= cos_w;

    // Geometry term in units of inv_d2. For a receiver that accepts light
    // from both sides, this is the mean of |dot(n, x)| / |x|^3 over the
    // emitter positions x relative to the receiver. It equals |cos_i| unless
    // the horizon of the receiver cuts the sphere, where 'cut' is an
    // approximation. The last term accounts for a receiver inside the
    // sphere.
    Float cos_i = dr::dot(n, v) * inv_d, abs_i = dr::abs(cos_i),
          cut = dr::fmadd(cos_i, cos_i, sin_u2) / (sin_u + sin_u),
          inner = (m2 - d2) * inv_d2,
          geom = dr::select(abs_i >= sin_u, abs_i, cut) + inner;

    // A one-sided receiver replaces |dot(n, x)| by max(dot(n, x), 0), which
    // is the average of dot(n, x) and its absolute value. The mean of the
    // former is cos_i (shell theorem), and the result vanishes when the
    // sphere is below the horizon.
    geom = dr::select(two_sided, geom, .5f * (cos_i + geom));

    // Interactions in a medium have a zero normal. Use a fit of the mean
    // inverse square distance in that case.
    geom = dr::select(
        dr::any(n != 0.f), geom,
        (1.f + inner) *
            dr::fmadd(sin_u2, dr::fmadd(sin_u2, .3f, .2f), 1.f));

    // The prefix sums in descend() require non-negative weights
    return dr::select(
        emits, dr::fmax(intensity * falloff * geom * inv_d2, 0.f), 0.f);
}

MI_VARIANT typename EmitterTree<Float, Spectrum>::Weights
EmitterTree<Float, Spectrum>::weights(const Point3f &p, const Normal3f &n,
                                      const Mask &two_sided) const {
    Weights w;
    size_t n_infinite = m_infinite_emitters.size();

    if (n_infinite == 0) {
        // The descent alone determines the selection probabilities
        w.tree = w.total = 1.f;
        return w;
    }

    // The root always exists, and this gather therefore needs no mask
    w.tree = node_weight(dr::gather<Node>(m_nodes, UInt32(0)), p, n, two_sided);

    // Limit the combined weight of the infinite emitters to that of the
    // tree (see the class documentation). The limit does not apply when the
    // tree has zero weight (e.g., the receiver faces away from every finite
    // emitter). Only the infinite emitters can be sampled in that case.
    w.infinite.resize(n_infinite);
    std::vector<Float> sampling_weight(n_infinite);
    Float sum = 0.f;
    Mask has_n = dr::any(n != 0.f);
    for (size_t k = 0; k < n_infinite; ++k) {
        auto rec = dr::gather<dr::Array<Float, 8>>(m_infinite_records,
                                                   UInt32((uint32_t) k));
        Float irradiance = rec[3];
        // A directional emitter only counts if it is in front of the surface
        if (has_flag(m_infinite_emitters[k]->flags(),
                     EmitterFlags::DeltaDirection)) {
            Float cos_i = -dr::dot(n, Vector3f(rec[0], rec[1], rec[2]));
            cos_i = dr::select(two_sided, dr::abs(cos_i), cos_i);
            irradiance = dr::select(has_n && cos_i <= 0.f, 0.f, irradiance);
        }
        w.infinite[k] = irradiance;
        sampling_weight[k] = rec[4];
        sum += irradiance;
    }
    Float scale = dr::select(sum > w.tree && w.tree > 0.f, w.tree / sum, 1.f);
    w.total = w.tree;
    for (size_t k = 0; k < n_infinite; ++k) {
        w.infinite[k] *= scale * sampling_weight[k];
        w.total += w.infinite[k];
    }
    return w;
}

MI_VARIANT std::tuple<typename EmitterTree<Float, Spectrum>::EmitterPtr, Float, Float>
EmitterTree<Float, Spectrum>::sample_emitter(const Interaction3f &ref,
                                             Float sample,
                                             const Mask &two_sided,
                                             Mask active) const {
    Point3f p = dr::detach(ref.p);
    Normal3f n = dr::detach(ref.n);
    size_t n_infinite = m_infinite_emitters.size();

    Weights w = weights(p, n, two_sided);

    sample = dr::fmin(sample, dr::OneMinusEpsilon<Float>);

    // Choose between the tree and the infinite emitters
    EmitterPtr emitter = nullptr;
    Float u = sample * w.total, acc = w.tree;
    Mask chosen_tree = u < w.tree, chosen = chosen_tree;
    Float weight = dr::select(chosen_tree, w.total / w.tree, 0.f);
    sample = dr::select(chosen_tree, u / w.tree, sample);

    for (size_t k = 0; k < n_infinite; ++k) {
        Mask pick = !chosen && w.infinite[k] > 0.f &&
                    (k + 1 == n_infinite || u < acc + w.infinite[k]);
        emitter = dr::select(
            pick, EmitterPtr(m_infinite_emitters[k].get()), emitter);
        weight = dr::select(pick, w.total / w.infinite[k], weight);
        sample = dr::select(pick, (u - acc) / w.infinite[k], sample);
        chosen |= pick;
        acc += w.infinite[k];
    }

    // Descend into the tree to find the emitter. The weight is zero if no
    // emitter can contribute, and the result then remains null.
    Mask in_tree = chosen_tree && active;
    UInt32 leaf = descend<false>(p, n, two_sided, weight, sample, in_tree);
    in_tree &= weight > 0.f;
    emitter = dr::select(in_tree,
                         dr::gather<EmitterPtr>(m_emitters, leaf, in_tree),
                         emitter);
    return { emitter, weight, sample };
}

MI_VARIANT Float EmitterTree<Float, Spectrum>::pdf_emitter(
    const Interaction3f &ref, const EmitterPtr &emitter,
    const Mask &two_sided, Mask active) const {
    if constexpr (!dr::is_jit_v<Float>) {
        if (!active || emitter == nullptr)
            return 0.f;
    }

    Point3f p = dr::detach(ref.p);
    Normal3f n = dr::detach(ref.n);
    size_t n_infinite = m_infinite_emitters.size();

    Weights w = weights(p, n, two_sided);
    Float inv_total = dr::select(w.total > 0.f, dr::rcp(w.total), 0.f);

    Float pdf = 0.f;
    for (size_t k = 0; k < n_infinite; ++k)
        pdf = dr::select(emitter == EmitterPtr(m_infinite_emitters[k].get()),
                         w.infinite[k] * inv_total, pdf);

    UInt32 code = emitter->emitter_tree_code();
    Mask in_tree = active && code != 0u;

    Float tree_pdf = w.tree * inv_total;
    descend<true>(p, n, two_sided, tree_pdf, code, in_tree);
    return dr::select(in_tree, tree_pdf, pdf);
}

MI_VARIANT template <bool Replay>
typename EmitterTree<Float, Spectrum>::UInt32 EmitterTree<Float, Spectrum>::descend(
    const Point3f &p, const Normal3f &n, const Mask &two_sided, Float &value,
    std::conditional_t<Replay, UInt32, Float> &aux, const Mask &active) const {
    // MSVC requires static storage to use this in the lambda without a capture
    static constexpr uint32_t Arity = detail::EmitterTreeArity;

    struct LoopState {
        /// ``child`` field of the current node
        UInt32 child;
        /// Inverse probability (sampling) or probability (replay) of the path
        Float value;
        /// Remapped sample or remaining path choices
        std::conditional_t<Replay, UInt32, Float> aux;
        /// Lanes still participating in the descent
        Mask active;
        DRJIT_STRUCT(LoopState, child, value, aux, active)
    // Start with the children of the root, which begin at slot 8
    } ls = { UInt32(Arity), value, aux, active };

    dr::tie(ls) = dr::while_loop(dr::make_tuple(ls),
        [](const LoopState &ls) { return ls.active; },
        [this, &p, &n, &two_sided](LoopState &ls) {
            // Load and evaluate the 8 children
            UInt32 base = ls.child & detail::EmitterTreeIndexMask;
            Float weight[Arity], prefix[Arity], sum = 0.f;
            UInt32 children[Arity];
            for (uint32_t c = 0; c < Arity; ++c) {
                Node node = dr::gather<Node>(m_nodes, base + c);
                weight[c] = node_weight(node, p, n, two_sided);
                children[c] = node[7];
                sum += weight[c];
                prefix[c] = sum;
            }

            UInt32 child;
            Float prob;
            if constexpr (Replay) {
                // Take the recorded child
                UInt32 choice = ls.aux & (Arity - 1u);
                ls.aux = ls.aux >> detail::EmitterTreeBits;
                prob = weight[0];
                child = children[0];
                for (uint32_t c = 1; c < Arity; ++c) {
                    Mask pick = choice == c;
                    prob = dr::select(pick, weight[c], prob);
                    child = dr::select(pick, children[c], child);
                }
                ls.value *= dr::select(sum > 0.f, prob / sum, 0.f);
            } else {
                // Choose the first child whose prefix sum exceeds the
                // scaled sample. The loop runs backwards and thus assigns
                // the lowest such child last. If all weights are zero, the
                // last child remains selected with zero probability, which
                // ends the descent with a zero weight.
                Float x = ls.aux * sum;
                child = children[Arity - 1];
                prob = weight[Arity - 1];
                Float lo = prefix[Arity - 2];
                for (uint32_t c = Arity - 1; c-- > 0;) {
                    Mask pick = x < prefix[c];
                    child = dr::select(pick, children[c], child);
                    prob = dr::select(pick, weight[c], prob);
                    lo = dr::select(pick, c == 0 ? Float(0.f) : prefix[c - 1], lo);
                }

                // Multiply by sum / prob at every level. Accumulating the
                // unnormalized weights separately could overflow or
                // underflow.
                Float inv_prob = dr::select(prob > 0.f, dr::rcp(prob), 0.f);
                ls.aux = dr::fmin(dr::fmax((x - lo) * inv_prob, 0.f),
                                  dr::OneMinusEpsilon<Float>);
                ls.value *= sum * inv_prob;
                ls.active &= prob > 0.f;
            }
            ls.child = child;
            ls.active &= (child & detail::EmitterTreeLeafFlag) == 0u;
        });

    value = ls.value;
    aux = ls.aux;
    return ls.child & detail::EmitterTreeIndexMask;
}

MI_VARIANT std::pair<typename EmitterTree<Float, Spectrum>::DirectionSample3f, Spectrum>
EmitterTree<Float, Spectrum>::sample_direction(const Interaction3f &ref,
                                               Point2f sample, Mask two_sided,
                                               Mask active) const {
    auto [emitter, weight, sample_x] =
        sample_emitter(ref, sample.x(), two_sided, active);
    active &= emitter != nullptr;
    if (dr::none_or<false>(active))
        return { dr::zeros<DirectionSample3f>(), Spectrum(0.f) };

    sample.x() = sample_x;
    auto [ds, spec] = emitter->sample_direction(ref, sample, active);
    ds.pdf *= dr::select(weight > 0.f, dr::rcp(weight), 0.f);
    spec *= weight;
    return { ds, spec };
}

MI_VARIANT Float EmitterTree<Float, Spectrum>::pdf_direction(
    const Interaction3f &ref, const DirectionSample3f &ds, Mask two_sided,
    Mask active) const {
    return ds.emitter->pdf_direction(ref, ds, active) *
           pdf_emitter(ref, ds.emitter, two_sided, active);
}

MI_IMPLEMENT_TRAVERSE_CB(EmitterTree, Object)

MI_INSTANTIATE_CLASS(EmitterTree)
NAMESPACE_END(mitsuba)
