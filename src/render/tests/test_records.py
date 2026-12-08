"""
These tests intend to thoroughly check the accessors, slicing and assignment
mechanics for data structures that support dynamically-sized vectorization.
"""

import pytest
import drjit as dr
import mitsuba as mi
import numpy as np


def test01_position_sample_construction_single(variant_scalar_rgb):
    record = mi.PositionSample3f()
    record.p = [0, 42, 0]
    record.n = [0, 0, 0.4]
    record.uv = [1, 2]
    record.pdf = 0.002
    record.delta = False
    record.time = 0
    expected = """PositionSample[
  p=[0, 42, 0],
  n=[0, 0, 0.4],
  p_err=0,
  uv=[1, 2],
  time=0,
  pdf=0.002,
  delta=0,
  prim_index=0
]"""
    assert str(record) == expected.strip()

    # SurfaceInteraction constructor
    si = mi.SurfaceInteraction3f()
    si.time = 50.5
    si.uv = [0.1, 0.8]
    si.prim_index = 7
    record = mi.PositionSample3f(si)
    assert record.time == si.time \
           and dr.all(record.uv == si.uv) \
           and record.pdf == 0.0 \
           and record.prim_index == si.prim_index


def test02_position_sample_construction_vec(variants_vec_backends_once):
    n_records = 5

    records = dr.zeros(mi.PositionSample3f, n_records)
    records.p = np.array([
        [1.0, 0.9, 0.7, 1.2, 1.5],
        [1.0, 0.9, 0.7, 1.5, 1.5],
        [1.0, 0.9, 0.7, 1.1, 1.5]])
    records.time = [0.0, 0.5, 0.7, 1.0, 1.5]

    expected = """PositionSample[
  p=[[1, 1, 1],
     [0.9, 0.9, 0.9],
     [0.7, 0.7, 0.7],
     [1.2, 1.5, 1.1],
     [1.5, 1.5, 1.5]],
  n=[[0, 0, 0],
     [0, 0, 0],
     [0, 0, 0],
     [0, 0, 0],
     [0, 0, 0]],
  p_err=[0, 0, 0, 0, 0],
  uv=[[0, 0],
      [0, 0],
      [0, 0],
      [0, 0],
      [0, 0]],
  time=[0, 0.5, 0.7, 1, 1.5],
  pdf=[0, 0, 0, 0, 0],
  delta=[0, 0, 0, 0, 0],
  prim_index=[0, 0, 0, 0, 0]
]"""

    assert str(records) == expected
    # SurfaceInteraction constructor
    si = dr.zeros(mi.SurfaceInteraction3f, n_records)
    si.time = [0.0, 0.5, 0.7, 1.0, 1.5]
    si.prim_index = [0, 2, 5, 1, 9]
    records = mi.PositionSample3f(si)
    assert dr.all(records.time == si.time)
    assert dr.all(records.prim_index == si.prim_index)


def test04_direction_sample_construction_single(variants_vec_backends_once):
    # Default constructor
    record = mi.DirectionSample3f()
    record.p = [1, 2, 3]
    record.n = [4, 5, 6]
    record.uv = [7, 8]
    record.d = [0, 42, -1]
    record.pdf = 0.002
    record.dist = 0.13

    assert dr.allclose(record.d, [0, 42, -1])
    assert str(record) == """DirectionSample[
  p=[[1, 2, 3]],
  n=[[4, 5, 6]],
  p_err=[0],
  uv=[[7, 8]],
  time=[],
  pdf=[0.002],
  delta=[],
  prim_index=[0],
  d=[[0, 42, -1]],
  dist=[0.13],
  emitter=[0x0]
]"""

    # Construct from two interactions: ds.d should start from the reference its.
    shape = mi.load_dict({
        'type': 'sphere',
        'emitter': { 'type' : 'area' }
    })
    its = dr.zeros(mi.SurfaceInteraction3f)
    its.p = [20, 3, 40.02]
    its.t = 1
    its.shape = shape
    ref = dr.zeros(mi.Interaction3f)
    ref.p = [1.6, -2, 35]
    record = mi.DirectionSample3f(None, its, ref)
    d = (its.p - ref.p) / dr.norm(its.p - ref.p)
    assert dr.allclose(record.d, d)


def test05_direction_sample_construction_vec(variants_vec_backends_once, np_rng):
    refs = np.array([[0.0, 0.5, 0.7],
                     [1.0, 1.5, 0.2],
                     [-1.3, 0.0, 99.1]])
    its = refs + np_rng.uniform(size=refs.shape)
    directions = its - refs
    directions /= np.expand_dims(np.linalg.norm(directions, axis=1), 0).T

    pdfs = [0.99, 1.0, 0.05]

    records_batch = dr.zeros(mi.DirectionSample3f, len(pdfs))
    records_batch.p = its
    records_batch.d = directions
    records_batch.pdf = pdfs

    # Switch back to scalar variant
    mi.set_variant('scalar_rgb')

    for i in range(len(pdfs)):
        it = mi.SurfaceInteraction3f()
        it.p = its[i, :]
        # Needs to be a "valid" (surface) interaction, otherwise interaction
        # will be assumed to have happened on an environment emitter.
        it.t = 0.1
        ref = dr.zeros(mi.Interaction3f)
        ref.p = refs[i, :]

    assert dr.allclose(records_batch.p, its)
    assert dr.allclose(records_batch.d, directions)
    assert dr.allclose(records_batch.pdf, pdfs)


def test06_prim_index_mesh_and_roundtrip(variants_all_rgb):
    mesh = mi.load_dict({"type": "cube"})
    mesh.add_attribute("face_id", np.arange(mesh.face_count(), dtype=np.float32)[:, None])
    mesh.add_attribute("vertex_pos", np.float32([mesh.vertex_position(i) for i in range(mesh.vertex_count())]).reshape(-1, 3))

    ref = dr.zeros(mi.Interaction3f)
    ref.p = mi.Point3f(3, 3, 3)
    s = mi.Point2f([0.3, 0.3], [0.2, 0.8]) if dr.is_jit_v(mi.Float) else mi.Point2f(0.3, 0.8)

    ps = mesh.sample_position(0.0, s)
    assert dr.all((ps.prim_index > 0) & (ps.prim_index < mesh.face_count()))
    assert dr.all(mesh.sample_direction(ref, s).prim_index == ps.prim_index)

    si = mi.SurfaceInteraction3f(ps, ref.wavelengths)
    si.shape = mi.ShapePtr(mesh) if dr.is_jit_v(mi.Float) else mesh
    assert dr.all(si.prim_index == ps.prim_index)
    dr.assert_allclose(mesh.eval_attribute_1("face_id", si), mi.Float(ps.prim_index))
    dr.assert_allclose(mesh.eval_attribute_3("vertex_pos", si), ps.p, atol=1e-5)

    ds = mi.DirectionSample3f(None, si, ref)
    assert dr.all(mi.PositionSample3f(si).prim_index == ps.prim_index)
    assert dr.all(ds.prim_index == ps.prim_index)
    assert dr.all(mi.SurfaceInteraction3f(ds, ref.wavelengths).prim_index == ps.prim_index)

