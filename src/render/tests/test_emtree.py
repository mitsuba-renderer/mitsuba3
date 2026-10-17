import pytest
import drjit as dr
import mitsuba as mi
import numpy as np


def many_lights(rng, n_point=20, n_area=8, n_spot=4, infinite=True, extra=None):
    """A scene with a mix of finite and infinite emitters"""
    d = {'type': 'scene'}
    for i in range(n_point):
        d[f'point_{i}'] = {
            'type': 'point',
            'position': rng.uniform(-5, 5, 3).tolist(),
            'intensity': float(rng.uniform(0.1, 5))
        }
    for i in range(n_area):
        d[f'area_{i}'] = {
            'type': 'rectangle',
            'to_world': mi.ScalarTransform4f()
                .translate(rng.uniform(-5, 5, 3).tolist())
                .rotate([1, 0, 0], float(rng.uniform(0, 180)))
                .rotate([0, 1, 0], float(rng.uniform(0, 180))),
            'emitter': {'type': 'area', 'radiance': float(rng.uniform(0.1, 5))}
        }
    for i in range(n_spot):
        d[f'spot_{i}'] = {
            'type': 'spot',
            'to_world': mi.ScalarTransform4f().look_at(
                rng.uniform(-5, 5, 3).tolist(), [0, 0, 0], [0, 0, 1]),
            'intensity': float(rng.uniform(1, 5)),
            'cutoff_angle': float(rng.uniform(10, 60))
        }
    if infinite:
        d['env'] = {'type': 'constant', 'radiance': 0.3}
        d['sun'] = {'type': 'directional', 'direction': [0.3, 0.2, -1],
                    'irradiance': 2.0}
    if extra:
        d.update(extra)
    return d


def receivers(rng, n):
    """Random reference points, a quarter of them without a normal"""
    p = rng.uniform(-6, 6, (n, 3)).astype(np.float32)
    nrm = rng.normal(size=(n, 3)).astype(np.float32)
    nrm /= np.linalg.norm(nrm, axis=1, keepdims=True)
    nrm[: n // 4] = 0
    ref = dr.zeros(mi.Interaction3f, n)
    ref.p = mi.Point3f(p.T)
    ref.n = mi.Normal3f(nrm.T)
    return ref


def picked(ds):
    """The emitter of a single sample"""
    return ds.emitter[0] if dr.is_jit_v(mi.Float) else ds.emitter


def check_pdf_consistency(scene, ref, sample, two_sided):
    """The replayed selection probability matches the sampled one, and
    inactive lanes yield a zero density"""
    ds, spec = scene.sample_emitter_direction(ref, sample, False, two_sided)
    spec = mi.unpolarized_spectrum(spec)
    dr.assert_true(dr.all(dr.isfinite(ds.pdf) & (ds.pdf >= 0) & dr.isfinite(spec.x)))
    # Area emitters keep a nonzero ds.pdf for back-facing samples whose
    # weight is zero, so only samples with a weight take part
    pdf = scene.pdf_emitter_direction(ref, ds, two_sided)
    valid = ~ds.delta & dr.any(spec != 0)
    dr.assert_true(dr.all(~valid | (dr.abs(pdf - ds.pdf) <= 1e-4 * ds.pdf)))
    dr.assert_true(dr.all(scene.pdf_emitter_direction(ref, ds, two_sided, False) == 0))
    return ds, spec


@pytest.mark.parametrize('kind', ['mixed', 'partial_groups', 'deep'])
@pytest.mark.parametrize('two_sided', [False, True])
def test01_pdf_consistency(variants_vec_backends_once_rgb, kind, two_sided):
    """Sampling and PDF replay agree on a tree with infinite and hidden
    emitters, on partially filled groups, and on leaves deeper than a
    balanced tree"""
    rng = np.random.default_rng(0)
    if kind == 'mixed':
        hidden = {'hidden': {'type': 'point', 'sampling_weight': 0.0}}
        scene = mi.load_dict(many_lights(rng, extra=hidden))
        n_tree = 32
    elif kind == 'partial_groups':
        scene = mi.load_dict(many_lights(rng, n_point=0, n_area=67, n_spot=0,
                                         infinite=False))
        n_tree = 67
    else:
        positions = np.geomspace(1, 1e6, 513)
        scene = mi.load_dict({
            'type': 'scene',
            **{f'light{i}': {'type': 'rectangle',
                             'to_world': mi.ScalarTransform4f().translate([float(x), 0, 0]),
                             'emitter': {'type': 'area'}}
               for i, x in enumerate(positions)},
        })
        n_tree = 513

    emitters = scene.emitters()
    codes = [e.emitter_tree_code() for e in emitters]
    in_tree = [c for c in codes if c != 0]
    assert len(in_tree) == n_tree and len(set(in_tree)) == n_tree
    assert all(c < 0x80000000 for c in in_tree)
    if kind == 'mixed':
        hidden = [i for i, e in enumerate(emitters) if e.id() == 'hidden']
        assert len(hidden) == 1 and codes[hidden[0]] == 0
    elif kind == 'deep':
        # Some leaves lie deeper than the four levels of a balanced tree
        assert max(codes) >= 1 << 15

    n = 8192
    ref = receivers(rng, n)
    sampler = mi.load_dict({'type': 'independent'})
    sampler.seed(0, n)
    # The first lanes draw the endpoints of the sample range
    index = dr.arange(mi.UInt32, n)
    sample = sampler.next_2d()
    sample.x = dr.select(index < 64, dr.select(index % 2 == 0, 0.0,
                                               dr.one_minus_epsilon(mi.Float)),
                         sample.x)
    ds, spec = check_pdf_consistency(scene, ref, sample, two_sided)
    if kind == 'mixed':
        # Every emitter but the hidden one is picked at some point
        picks = set(emitters.index(e) for e in ds.emitter if e is not None)
        assert picks == set(range(len(emitters))) - set(hidden)


def test02_unbiased(variants_vec_backends_once_rgb):
    """The tree and the selection by weight estimate the same incident
    radiance"""
    rng = np.random.default_rng(2)
    n = 1 << 18
    ref = dr.zeros(mi.Interaction3f, n)
    sampler = mi.load_dict({'type': 'independent'})
    d = many_lights(rng, n_point=10, n_area=6, n_spot=3)
    ref.p = mi.Point3f(0.3, -0.2, 0.1)
    ref.n = mi.Normal3f(0, 0, 1)

    means = []
    for emitter_tree in [True, False]:
        d['emitter_tree'] = emitter_tree
        scene = mi.load_dict(d)
        sampler.seed(1, n)
        ds, spec = scene.sample_emitter_direction(ref, sampler.next_2d(),
                                                  False, False)
        # Only the hemisphere above the receiver counts
        cos = dr.maximum(dr.dot(ds.d, ref.n), 0)
        means.append(dr.mean(mi.unpolarized_spectrum(spec).x * cos))
    dr.assert_allclose(means[0], means[1], rtol=0.03)


@pytest.mark.parametrize('infinite', [False, True])
def test03_one_sided(variants_all_backends_once, infinite):
    """A one-sided receiver facing away from every finite emitter never
    samples them, and draws from the infinite emitters alone when there
    are any"""
    rng = np.random.default_rng(3)
    scene = mi.load_dict(many_lights(rng, n_point=10, n_area=4, n_spot=2,
                                     infinite=infinite))
    finite = [e for e in scene.emitters()
              if not mi.has_flag(e.flags(), mi.EmitterFlags.Infinite)]
    for e in finite:
        assert e.bounds().bbox.max.z <= 7.0

    ref = dr.zeros(mi.Interaction3f)
    ref.p = mi.Point3f(0, 0, 8)
    ref.n = mi.Normal3f(0, 0, 1)
    for u in np.linspace(0, 0.99, 8):
        sample = mi.Point2f(float(u), 0.7)
        ds, _ = scene.sample_emitter_direction(ref, sample, False, False)
        if infinite:
            assert picked(ds) not in finite
        else:
            dr.assert_true(dr.all(ds.pdf == 0))
        ds, _ = scene.sample_emitter_direction(ref, sample, False, True)
        dr.assert_true(dr.all(ds.pdf != 0))


@pytest.mark.parametrize('case', ['disabled', 'single', 'no_bounds', 'animated'])
def test04_selection_by_weight(variants_all_backends_once, case):
    """The scene selects emitters by sampling weight when the tree is
    disabled, when only one emitter can be selected, when an emitter cannot
    provide bounds, and when an emitter is animated"""
    T = mi.ScalarTransform4f
    if case == 'disabled':
        d = {'emitter_tree': False,
             'a': {'type': 'point', 'position': [1, 0, 0], 'sampling_weight': 3.0},
             'b': {'type': 'point', 'position': [-1, 0, 0], 'sampling_weight': 1.0}}
        picks = [(0.1, 'a', 4.0 / 3.0), (0.9, 'b', 4.0)]
    elif case == 'single':
        d = {'a': {'type': 'point', 'position': [1, 0, 0]},
             'hidden': {'type': 'point', 'position': [-1, 0, 0],
                        'sampling_weight': 0.0},
             'env': {'type': 'constant', 'visibility': 'primary'}}
        picks = [(0.1, 'a', 1.0), (0.9, 'a', 1.0)]
    elif case == 'animated':
        d = {'a': {'type': 'point', 'position': [1, 0, 0]},
             'b': {'type': 'point',
                   'to_world': mi.AnimatedTransform4f({
                       0.0: T().translate([-1, 0, 0]),
                       1.0: T().translate([-2, 0, 0])})}}
        picks = [(0.1, 'a', 2.0), (0.9, 'b', 2.0)]
    else:
        class NoBounds(mi.Emitter):
            """An emitter without bounds() disables the tree with a warning"""
            def __init__(self, props):
                mi.Emitter.__init__(self, props)
                self.m_flags = mi.EmitterFlags.DeltaPosition

            def sample_direction(self, it, sample, active=True):
                ds = dr.zeros(mi.DirectionSample3f, dr.width(it)) \
                    if dr.is_jit_v(mi.Float) else mi.DirectionSample3f()
                return ds, mi.Spectrum(0.0)

            def bbox(self):
                return mi.ScalarBoundingBox3f([0, 0, 1])

            def to_string(self):
                return 'NoBounds[]'

        mi.register_emitter('nobounds', NoBounds)
        d = {'a': {'type': 'nobounds'},
             'b': {'type': 'point', 'position': [-1, 0, 0]}}
        picks = [(0.9, 'b', 2.0)]

    scene = mi.load_dict({'type': 'scene', **d})
    emitters = {e.id(): e for e in scene.emitters()}
    assert all(e.emitter_tree_code() == 0 for e in scene.emitters())
    ref = dr.zeros(mi.Interaction3f)
    for u, name, weight in picks:
        ds, spec = scene.sample_emitter_direction(ref, mi.Point2f(u, 0.5), False)
        assert picked(ds) == emitters[name]
        dr.assert_allclose(mi.unpolarized_spectrum(spec).x, weight)


def test05_parameter_update(variants_all_backends_once):
    """Moving an emitter rebuilds the tree"""
    scene = mi.load_dict({
        'type': 'scene',
        'a': {'type': 'point', 'position': [1, 0, 0]},
        'b': {'type': 'point', 'position': [-1, 0, 0]},
        'c': {'type': 'point', 'position': [0, 1, 0]},
    })
    ref = dr.zeros(mi.Interaction3f)
    ref.p = mi.Point3f(0.9, 0, 0)

    def pick(u):
        ds, _ = scene.sample_emitter_direction(ref, mi.Point2f(u, 0.5), False)
        return scene.emitters().index(picked(ds))

    # The emitter at [1, 0, 0] dominates
    assert pick(0.5) == 0

    params = mi.traverse(scene)
    params['a.to_world'] = mi.Transform4f().translate([-10, 0, 0])
    params['b.to_world'] = mi.Transform4f().translate([0.95, 0, 0])
    params.update()
    assert pick(0.5) == 1


@pytest.mark.parametrize('radiance, weight, portal, share', [
    (1e4, 1, False, 0.5), (1e-4, 1, False, 0.0), (1e4, 4, False, 0.8),
    (1e4, 1, True, 0.5)])
def test06_infinite_cap(variants_vec_backends_once_rgb, radiance, weight,
                        portal, share):
    """A bright sky never outweighs the tree. The sampling weight of the sky
    applies after this limit, and portals do not change the selection."""
    n = 1 << 14
    ref = dr.zeros(mi.Interaction3f, n)
    ref.n = mi.Normal3f(0, 0, 1)
    sampler = mi.load_dict({'type': 'independent'})
    sampler.seed(0, n)
    d = {
        'type': 'scene',
        'light1': {'type': 'point', 'position': [0, 0, 1], 'intensity': 1.0},
        'light2': {'type': 'point', 'position': [0, 0.1, 1], 'intensity': 1.0},
        'sky': {'type': 'constant', 'radiance': radiance,
                'sampling_weight': weight},
    }
    if portal:
        d['window'] = {'type': 'portal',
                       'to_world': mi.ScalarTransform4f().translate([0, 0, 2])}
    scene = mi.load_dict(d)
    assert len(scene.portals()) == int(portal)
    ds, spec = scene.sample_emitter_direction(ref, sampler.next_2d(), False, False)
    sky = dr.mean(dr.select(ds.emitter == scene.environment(), 1.0, 0.0))[0]
    assert abs(sky - share) < 0.02
    check_pdf_consistency(scene, ref, sampler.next_2d(), False)


@pytest.mark.parametrize('infinite, auto_opaque', [(False, False), (True, True)])
def test07_frozen_tree_rebuild(variants_vec_backends_once_rgb, infinite, auto_opaque):
    """Frozen sampling and PDF replay see the buffers owned by the rebuilt tree."""
    def transform(x):
        return mi.ScalarTransform4f().translate([x, 0, 3]).rotate([1, 0, 0], 180)

    d = {'type': 'scene'}
    for name, x in [('a', -3), ('b', 0), ('c', 3)]:
        d[name] = {'type': 'rectangle', 'to_world': transform(x),
                   'emitter': {'type': 'area', 'radiance': 1.0}}
    if infinite:
        d['env'] = {'type': 'constant', 'radiance': 0.3}
    scene = mi.load_dict(d)
    params = mi.traverse(scene)
    ref = dr.zeros(mi.Interaction3f)
    sample = mi.Point2f(dr.linspace(mi.Float, 0.001, 0.999, 128), 0.5)

    def sample_and_pdf(scene, ref, sample):
        ds, spec = scene.sample_emitter_direction(ref, sample, False)
        pdf = scene.pdf_emitter_direction(ref, ds)
        return ds.p, ds.pdf, spec, pdf

    frozen = dr.freeze(sample_and_pdf, auto_opaque=auto_opaque)
    first = None
    for i in range(3):
        params['a.to_world'] = mi.Transform4f(transform(-3 + 0.5 * i))
        params['b.emitter.radiance.value'] = mi.Color3f(1 + i)
        if infinite:
            params['env.radiance.value'] = mi.Color3f(0.3 + i)
        params.update()

        result = frozen(scene, ref, sample)
        expected = sample_and_pdf(scene, ref, sample)
        for actual, reference in zip(result, expected):
            dr.assert_allclose(actual, reference, rtol=1e-5, atol=1e-6)
        dr.assert_allclose(result[1], result[3], rtol=1e-4)
        if first is None:
            first = result[2]
        else:
            assert not dr.allclose(first, result[2])
    # auto_opaque promotes the changing radiance literal on the second call.
    assert frozen.n_recordings == (2 if auto_opaque else 1)


@pytest.mark.parametrize('integrator', ['path', 'direct', 'prb', 'prb_projective',
                                        'direct_projective'])
def test08_back_facing_receiver(variants_vec_backends_once_rgb, integrator):
    """Delta emitters lighting a two-sided surface seen from the back."""
    if integrator.startswith(('prb', 'direct_')) and not dr.is_diff_v(mi.Float):
        pytest.skip('requires an AD variant')
    d = {
        'type': 'scene',
        'integrator': {'type': integrator},
        'sensor': {'type': 'perspective', 'fov': 30,
                   'to_world': mi.ScalarTransform4f().look_at([0, 0, -3], [0, 0, 0], [0, 1, 0]),
                   'film': {'type': 'hdrfilm', 'width': 8, 'height': 8}},
        'plane': {'type': 'rectangle', 'bsdf': {'type': 'twosided', 'bsdf': {'type': 'diffuse'}}},
        'a': {'type': 'point', 'position': [0.5, 0, -1]},
        'b': {'type': 'point', 'position': [-0.5, 0, -1]},
    }
    means = []
    for emitter_tree in (True, False):
        d['emitter_tree'] = emitter_tree
        means.append(dr.mean(mi.render(mi.load_dict(d), spp=64), axis=None))
    assert means[1] > 0
    dr.assert_allclose(means[0], means[1], rtol=0.02)
