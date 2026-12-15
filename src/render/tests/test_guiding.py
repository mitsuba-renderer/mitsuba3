import numpy as np
import pytest
import drjit as dr
import mitsuba as mi


def test01_octree_construct_invariants(variants_vec_backends_once_rgb):
    """OcSpaceDistr.construct_octree() builds a valid partition of [0, 1]^3
    whose leaf volumes sum to 1.0 across point counts and depths."""
    from mitsuba.python.ad.guiding import OcSpaceDistr

    rng = np.random.default_rng(7)
    pts_np = rng.uniform(0.15, 0.85, size=(3, 5000)).astype(np.float32)
    pts = mi.Point3f(pts_np[0], pts_np[1], pts_np[2])

    oc = OcSpaceDistr.__new__(OcSpaceDistr)
    oc.max_leaf_count = 1 << 24
    oc.prepartition_x_slices = 16
    oc.max_depth = 6
    oc.debug_logs = False

    bmin, bmax = oc.construct_octree(pts)
    n_leaves = dr.width(bmin)
    assert n_leaves > 16
    assert dr.all(bmax > bmin, axis=None)
    assert dr.all(bmin >= -1e-6, axis=None) and dr.all(bmax <= 1.0 + 1e-6, axis=None)
    vol_sum = float(dr.sum(dr.prod(bmax - bmin)).array[0])
    assert np.isclose(vol_sum, 1.0, atol=1e-4)


def test02_octree_max_leaf_count_boundary(variants_vec_backends_once_rgb):
    """Verify max_leaf_count caps octree subdivision without OOB writes."""
    from mitsuba.python.ad.guiding import OcSpaceDistr

    rng = np.random.default_rng(11)
    pts_np = rng.uniform(0.05, 0.95, size=(3, 2000)).astype(np.float32)
    pts = mi.Point3f(pts_np[0], pts_np[1], pts_np[2])

    oc = OcSpaceDistr.__new__(OcSpaceDistr)
    oc.max_leaf_count = 64
    oc.prepartition_x_slices = 8
    oc.max_depth = 6
    oc.debug_logs = False

    with pytest.raises(RuntimeError, match='max_leaf_count'):
        oc.construct_octree(pts)
