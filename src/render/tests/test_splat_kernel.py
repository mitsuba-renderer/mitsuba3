import pytest
import drjit as dr
import mitsuba as mi
import numpy as np


def _cbox(integrator, rfilter="gaussian", res=64):
    d = mi.cornell_box()
    d["integrator"] = {"type": integrator}
    if integrator != "direct":
        d["integrator"]["max_depth"] = 6
    d["sensor"]["film"]["width"] = d["sensor"]["film"]["height"] = res
    d["sensor"]["film"]["rfilter"] = {"type": rfilter}
    return mi.load_dict(d)


def _ir(k):
    s = k.source
    return s.getvalue() if hasattr(s, "getvalue") else str(s)


@pytest.mark.parametrize("integrator", ["path", "direct", "prb"])
@pytest.mark.parametrize("rfilter", ["box", "gaussian"])
@pytest.mark.parametrize("spp", [1, 4])
def test01_cuda_splat_in_separate_kernel(variant_cuda_ad_rgb, integrator, rfilter, spp):
    scene = _cbox(integrator, rfilter)
    mi.render(scene, spp=spp, seed=3)  # warm up

    with dr.kernel_history() as kh:
        img = mi.render(scene, spp=spp, seed=3)
        dr.eval(img)
    ks = [k for k in kh if k.type == dr.KernelType.JIT and k.size > 1]

    # The splat (atomics) runs in a plain CUDA kernel after the OptiX one
    i = [j for j, k in enumerate(ks) if k.uses_optix]
    assert len(i) == 1
    assert "red.global" not in _ir(ks[i[0]])
    assert any(not k.uses_optix and k.size == ks[i[0]].size and "red.global" in _ir(k)
               for k in ks[i[0] + 1:])

    # Same estimate as LLVM (identical random numbers)
    if "llvm_ad_rgb" not in mi.variants():
        return
    img = np.array(img)
    mi.set_variant("llvm_ad_rgb")
    ref = np.array(mi.render(_cbox(integrator, rfilter), spp=spp, seed=3))
    mi.set_variant("cuda_ad_rgb")
    assert abs(img.mean() - ref.mean()) < 1e-3 * ref.mean()
    assert np.median(np.abs(img - ref)) < 1e-4


@pytest.mark.parametrize("integrator", ["path", "prb"])
def test02_evaluate_false_stays_lazy(variant_cuda_ad_rgb, integrator):
    # With evaluate=False, render() must not launch anything
    scene = _cbox(integrator, res=8)
    integrator_ = scene.integrator()
    integrator_.render(scene, spp=1, develop=False)  # warm up
    with dr.kernel_history() as kh:
        integrator_.render(scene, spp=1, develop=False, evaluate=False)
    assert len([k for k in kh if k.type == dr.KernelType.JIT]) == 0
