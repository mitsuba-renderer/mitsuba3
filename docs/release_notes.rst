Release notes
=============

Being an experimental research framework, Mitsuba 3 does not strictly follow the
`Semantic Versioning <https://semver.org/>`__ convention. That said, we will
strive to document breaking API changes in the release notes below.

Mitsuba 3.10.0
--------------
*December 23, 2026*

- **New scenes**. The :doc:`gallery <src/gallery>` now provides a large set of
  high-quality interior scenes by `Evermotion <https://evermotion.org/>`__. The
  Mitsuba conversion of these scenes is available under a liberal `CC BY 4.0
  <https://creativecommons.org/licenses/by/4.0/>`__ license.

  Many features in this release were motivated by challenges posed by these
  large production assets. See the :doc:`gallery page <src/gallery>` for the
  full set.

  .. grid:: 2
      :class-container: scene-grid

      .. grid-item-card:: `Archinteriors 57 #1 <https://files.mitsuba-renderer.org/evermotion/AI57_001.zip>`__
          :columns: 6
          :class-title: sd-text-center sd-font-weight-bold
          :class-body: sd-text-center

          .. container:: scene-views

              .. image:: https://files.mitsuba-renderer.org/evermotion/AI57_001_cam01_thumb.jpg
                  :target: https://files.mitsuba-renderer.org/evermotion/AI57_001_cam01.jpg
                  :alt: Archinteriors 57 #1, view 1
                  :loading: lazy

              .. image:: https://files.mitsuba-renderer.org/evermotion/AI57_001_cam02_thumb.jpg
                  :target: https://files.mitsuba-renderer.org/evermotion/AI57_001_cam02.jpg
                  :alt: Archinteriors 57 #1, view 2
                  :loading: lazy

          .. container:: scene-info

              1.4 GiB, 2 views

      .. grid-item-card:: `Archinteriors 57 #7 <https://files.mitsuba-renderer.org/evermotion/AI57_007.zip>`__
          :columns: 6
          :class-title: sd-text-center sd-font-weight-bold
          :class-body: sd-text-center

          .. container:: scene-views

              .. image:: https://files.mitsuba-renderer.org/evermotion/AI57_007_cam01_thumb.jpg
                  :target: https://files.mitsuba-renderer.org/evermotion/AI57_007_cam01.jpg
                  :alt: Archinteriors 57 #7, view 1
                  :loading: lazy

              .. image:: https://files.mitsuba-renderer.org/evermotion/AI57_007_cam02_thumb.jpg
                  :target: https://files.mitsuba-renderer.org/evermotion/AI57_007_cam02.jpg
                  :alt: Archinteriors 57 #7, view 2
                  :loading: lazy

          .. container:: scene-info

              1.7 GiB, 2 views

      .. grid-item-card:: `Archinteriors 57 #8 <https://files.mitsuba-renderer.org/evermotion/AI57_008.zip>`__
          :columns: 6
          :class-title: sd-text-center sd-font-weight-bold
          :class-body: sd-text-center

          .. container:: scene-views

              .. image:: https://files.mitsuba-renderer.org/evermotion/AI57_008_cam01_thumb.jpg
                  :target: https://files.mitsuba-renderer.org/evermotion/AI57_008_cam01.jpg
                  :alt: Archinteriors 57 #8, view 1
                  :loading: lazy

              .. image:: https://files.mitsuba-renderer.org/evermotion/AI57_008_cam02_thumb.jpg
                  :target: https://files.mitsuba-renderer.org/evermotion/AI57_008_cam02.jpg
                  :alt: Archinteriors 57 #8, view 2
                  :loading: lazy

          .. container:: scene-info

              1.8 GiB, 2 views

      .. grid-item-card:: `Archinteriors 57 #9 <https://files.mitsuba-renderer.org/evermotion/AI57_009.zip>`__
          :columns: 6
          :class-title: sd-text-center sd-font-weight-bold
          :class-body: sd-text-center

          .. container:: scene-views

              .. image:: https://files.mitsuba-renderer.org/evermotion/AI57_009_cam01_thumb.jpg
                  :target: https://files.mitsuba-renderer.org/evermotion/AI57_009_cam01.jpg
                  :alt: Archinteriors 57 #9, view 1
                  :loading: lazy

              .. image:: https://files.mitsuba-renderer.org/evermotion/AI57_009_cam02_thumb.jpg
                  :target: https://files.mitsuba-renderer.org/evermotion/AI57_009_cam02.jpg
                  :alt: Archinteriors 57 #9, view 2
                  :loading: lazy

          .. container:: scene-info

              1.7 GiB, 2 views

- **Custom shapes**. Custom shapes can now be implemented entirely in Python by
  subclassing :py:class:`mi.Shape <mitsuba.Shape>`. Dr.Jit symbolically traces
  the underlying :py:func:`ray_intersect_preliminary()
  <mitsuba.Shape.ray_intersect_preliminary>` function and generates efficient
  CPU/GPU code targeting OptiX, Metal, and Embree/LLVM.

  Shapes were previously an awkward special case in Mitsuba's otherwise
  extensible plugin system that required backend-specific native
  implementations. This change removes that long-standing limitation. A
  :ref:`companion notebook <sec-other-tutos>` demonstrates the new
  feature with a Mandelbulb fractal implemented in a few lines of Python.

  .. container:: figure-row

      .. figure:: https://d38rqfq1h7iukm.cloudfront.net/media/uploads/wjakob/2026/12/22/mandelbulb_code.png
          :class: framed
          :figwidth: 61%
          :alt: Python implementation of the Mandelbulb shape
          :target: https://d38rqfq1h7iukm.cloudfront.net/media/uploads/wjakob/2026/12/22/mandelbulb_code.png

          Complete shape implementation

      .. figure:: https://d38rqfq1h7iukm.cloudfront.net/media/uploads/wjakob/2026/12/22/mandelbulb.jpg
          :class: framed
          :figwidth: 37%
          :alt: Rendering
          :target: https://d38rqfq1h7iukm.cloudfront.net/media/uploads/wjakob/2026/12/22/mandelbulb.jpg

          Rendered fractal

  A shape may represent a single geometric primitive or an aggregate containing
  many sub-primitives. All Mitsuba shapes with custom intersection routines
  (:ref:`sphere <shape-sphere>`, :ref:`disk <shape-disk>`, :ref:`cylinder
  <shape-cylinder>`, :ref:`ellipsoids <shape-ellipsoids>`, and :ref:`sdfgrid
  <shape-sdfgrid>`) were migrated to the new interface as part of this change.
  Previously, shapes had to provide four versions of each intersection routine.
  This unification removes roughly 3.3K lines of code from Mitsuba.
  (PR `#1967 <https://github.com/mitsuba-renderer/mitsuba3/pull/1967>`__).

- **Animation and motion blur**. Mitsuba can now represent and render motion
  blur due to moving sensors, emitters, and shapes.

  .. container:: figure-row

      .. figure:: https://d38rqfq1h7iukm.cloudfront.net/media/uploads/wjakob/2026/12/22/motion_blur.jpg
          :class: framed
          :figwidth: 100%
          :alt: Robot arm moving a ring between pegs

          A moving robot arm rendered with motion blur (courtesy of `Delio Vicini
          <https://github.com/dvicini>`__)

  At the XML level, a new ``<animation>`` tag lists keyframes in place of a
  ``<transform>``:

  .. code-block:: xml

      <animation name="to_world">
          <transform time="0.0">
              <translate value="0, 0, 0"/>
          </transform>
          <transform time="1.0">
              <translate value="1, 0, 0"/>
          </transform>
      </animation>

  The feature builds on native time support in the OptiX, Metal, and Embree
  backends. For details, see the :ref:`documentation section on animation
  <sec-animation>`.
  (PR `#1869 <https://github.com/mitsuba-renderer/mitsuba3/pull/1869>`__,
  contributed by `Delio Vicini <https://github.com/dvicini>`__).

- **Emitters**:

  - Mitsuba now uses an emitter tree
    to importance sample emitters according to their estimated contribution
    similar to Conty Estevez and Kulla
    :cite:`Conty2018Importance`. Set the scene parameter
    ``emitter_tree`` to ``false`` to disable this feature.
    (PR `#2017 <https://github.com/mitsuba-renderer/mitsuba3/pull/2017>`__).

    .. container:: figure-row

        .. figure:: https://d38rqfq1h7iukm.cloudfront.net/media/uploads/wjakob/2026/12/22/emitter_tree_off_top.jpg
            :class: framed
            :figwidth: 49%
            :alt: Restaurant interior rendered without the emitter tree
            :target: https://d38rqfq1h7iukm.cloudfront.net/media/uploads/wjakob/2026/12/22/emitter_tree_off_top.jpg

            Emitter tree disabled

        .. figure:: https://d38rqfq1h7iukm.cloudfront.net/media/uploads/wjakob/2026/12/22/emitter_tree_on_top.jpg
            :class: framed
            :figwidth: 49%
            :alt: Restaurant interior rendered with the emitter tree
            :target: https://d38rqfq1h7iukm.cloudfront.net/media/uploads/wjakob/2026/12/22/emitter_tree_on_top.jpg

            Emitter tree *enabled*

  - The new :ref:`portal <emitter-portal>` emitter marks windows, doors, and
    similar openings through which the :ref:`constant <emitter-constant>` and
    :ref:`envmap <emitter-envmap>` emitters illuminate an interior scene.
    (PR `#1953 <https://github.com/mitsuba-renderer/mitsuba3/pull/1953>`__).

  - Area lights accept a ``twosided`` parameter to emit from both sides.
    (commit `b9286d <https://github.com/mitsuba-renderer/mitsuba3/commit/b9286db17cbb4938cfc43418b2e5b1cf95a2f01f>`__).

  - The :ref:`directional <emitter-directional>` emitter has a new ``angle``
    parameter that specifies an angular diameter to produce soft shadows.
    (commit `67bcc3 <https://github.com/mitsuba-renderer/mitsuba3/commit/67bcc3285359ca99a530d227a80d20ba3b9d7ae1>`__).

  - ⚠️ The ``position`` parameter of the :ref:`point <emitter-point>` emitter is
    no longer exposed by :py:func:`mi.traverse() <mitsuba.traverse>`. Replace
    ``params['emitter.position']`` with ``params['emitter.to_world']`` and a
    translation. The ``position`` scene description property is unchanged.
    (PR `#1869 <https://github.com/mitsuba-renderer/mitsuba3/pull/1869>`__).

- **Mesh representation**. The :py:class:`Mesh <mitsuba.Mesh>` class underwent a
  substantial rewrite.
  (PRs `#1933 <https://github.com/mitsuba-renderer/mitsuba3/pull/1933>`__,
  `#1934 <https://github.com/mitsuba-renderer/mitsuba3/pull/1934>`__).
  Improvements include:

  - It can represent discontinuous attributes (e.g., normals, UVs)
    without geometric seams.

  - It can directly ingest corner-indexed meshes (e.g., from OBJ files or
    Blender) and efficiently convert them into its representation.

  - It tightly packs mesh data into an interleaved representation compatible
    with packet loads/atomics for efficient use in a GPU renderer.

  - It smoothly interpolates vertex tangents to avoid tessellation artifacts
    that were present in older Mitsuba versions when rendering anisotropic
    materials. The interpolation follows the standard `MikkTSpace
    <https://github.com/mmikk/MikkTSpace>`__ convention, which enables seamless
    exchange of normal maps between Mitsuba and other 3D modeling applications.

    .. container:: figure-row

        .. figure:: https://d38rqfq1h7iukm.cloudfront.net/media/uploads/wjakob/2026/12/22/tangents_old.png
            :class: framed
            :figwidth: 49%
            :alt: Anisotropic material with per-face tangents

            Per-face tangents (old)

        .. figure:: https://d38rqfq1h7iukm.cloudfront.net/media/uploads/wjakob/2026/12/22/tangents_new.png
            :class: framed
            :figwidth: 49%
            :alt: Anisotropic material with interpolated tangents

            Interpolated tangents (new)

  - The face winding order now consistently defines the orientation of a mesh.

  - The directed edge adjacency data structure moved into a more fully featured
    standalone :py:class:`mi.DirectedEdge <mitsuba.DirectedEdge>` class that a
    mesh builds on demand via :py:meth:`mesh.dedge() <mitsuba.Mesh.dedge>`.

  ⚠️ **WARNING** ⚠️: This is an **API-breaking change**. Code that constructs
  meshes or touches mesh scene parameters must be updated as follows.

  - **Scene parameters**. A mesh with ``F`` faces and ``V`` vertices further
    consists of ``P`` surface positions and ``N`` normal groups
    (``P <= N <= V``). The parameters exposed by :py:func:`mi.traverse()
    <mitsuba.traverse>` changed name and shape.

    ============================== ==========================================
    Before (flat buffer)           After (tensor)
    ============================== ==========================================
    ``vertex_positions`` ``[3V]``  ``positions``, ``(P, 3)``
    ``vertex_normals`` ``[3V]``    ``normals``, ``(N, 3)``
    ``vertex_texcoords`` ``[2V]``  ``texcoords``, ``(V, 2)``
    ``faces`` ``[3F]``             ``faces``, ``(F, 3)``
    vertex attribute ``[dV]``      ``(V, d)``, and ``(F, d)`` per face
    ============================== ==========================================

    The new ``position_index`` ``[V]`` and ``normal_index`` ``[V]`` entries are
    empty by default and indicate that there
    is no indirection for positions/normals.

    Because the values are now tensors, the flat buffer boilerplate code that
    used to surround scene parameter updates tends to disappear:

    .. code-block:: python

        # Before
        v = dr.unravel(mi.Point3f, params['teapot.vertex_positions'])
        v.z += 0.5
        params['teapot.vertex_positions'] = dr.ravel(v)

        # After
        params['teapot.positions'] += mi.TensorXf([[0, 0, 0.5]])

    An operation that does need the structure-of-arrays layout, such as applying
    a :py:attr:`Transform4f <mitsuba.Transform4f>`, converts in either direction
    via ``flip_axes``:

    .. code-block:: python

        # Before
        v = dr.unravel(mi.Point3f, params['bunny.vertex_positions'])
        params['bunny.vertex_positions'] = dr.ravel(trafo @ v)

        # After
        v = mi.Point3f(params['bunny.positions'], flip_axes=True)
        params['bunny.positions'] = mi.TensorXf(trafo @ v, flip_axes=True)

    Sizes are editable: a step that resizes a mesh (e.g. remeshing) simply
    writes the new tensors and calls ``update()``.

    .. code-block:: python

        params['shape.faces']     = mi.TensorXu(new_faces)
        params['shape.positions'] = mi.TensorXf(new_positions)
        params.update()

  - **Construction**. Building a mesh is now a single call that supplies the
    data up front:

    .. code-block:: python

        # Before
        mesh = mi.Mesh("wavydisk", vertex_count=N, face_count=N - 1,
                       has_vertex_normals=False, has_vertex_texcoords=False)
        params = mi.traverse(mesh)
        params['vertex_positions'] = dr.ravel(vertex_pos)    # mi.Point3f
        params['faces'] = dr.ravel(face_indices)             # mi.Vector3u
        params.update()

        # After
        mesh = mi.Mesh("wavydisk",
                       faces=face_indices,                   # (F, 3) TensorXu
                       positions=vertex_pos)                 # (P, 3) TensorXf

    The constructor optionally also accepts ``normals``, ``texcoords``,
    ``position_index``, and ``normal_index``. Alternatively, an empty mesh
    created via ``mi.Mesh(name)`` can be built by calling
    :py:meth:`from_fields() <mitsuba.Mesh.from_fields>` (the same parameters as
    above), :py:meth:`from_corners() <mitsuba.Mesh.from_corners>`
    (corner-indexed data as produced by OBJ files or DCC applications), or
    :py:meth:`from_packed() <mitsuba.Mesh.from_packed>` (the packed
    representation verbatim).

  - **Winding order**: The face winding order now defines the surface orientation
    via the right hand rule, and shading normals are kept in the same hemisphere.
    Mesh-based shapes bake ``flip_normals`` and ``to_world`` into the vertex
    positions and winding order at construction time.

  - **Method renames**. The following members were renamed for consistency:

    ============================================ ==============================
    Before                                       After
    ============================================ ==============================
    ``faces_buffer()``                           :py:meth:`faces() <mitsuba.Mesh.faces>`
    ``vertex_positions_buffer()``                :py:meth:`positions() <mitsuba.Mesh.positions>`
    ``vertex_normals_buffer()``                  :py:meth:`normals() <mitsuba.Mesh.normals>`
    ``vertex_texcoords_buffer()``                :py:meth:`texcoords() <mitsuba.Mesh.texcoords>`
    ``attribute_buffer(name)``                   :py:meth:`attribute(name) <mitsuba.Mesh.attribute>`
    ``has_vertex_texcoords()``                   :py:meth:`has_texcoords() <mitsuba.Mesh.has_texcoords>`
    ``has_vertex_normals()``                     :py:meth:`has_normals() <mitsuba.Mesh.has_normals>`
    ``recompute_vertex_normals()``               :py:meth:`recompute_normals() <mitsuba.Mesh.recompute_normals>`
    ``mesh.merge(other)``                        :py:meth:`mi.Mesh.merge(shapes) <mitsuba.Mesh.merge>`
    ``build_directed_edges()``                   :py:meth:`dedge() <mitsuba.Mesh.dedge>`
    ``opposite_dedge(e)``                        :py:meth:`dedge_opposite(e) <mitsuba.Mesh.dedge_opposite>`
    ``edge_indices(f, i)``                       :py:meth:`dedge_indices(3 * f + i) <mitsuba.Mesh.dedge_indices>`
    ============================================ ==============================

- **Packed containers**. The new ``.packed`` :ref:`file format
  <sec-packed-format>` bundles the meshes and textures of a scene in a container
  that is memory-mapped and decompressed straight into the memory used by the
  renderer. :py:meth:`mitsuba.Mesh.write_packed` and the new :ref:`packed
  <shape-packed>` shape plugin store and load meshes in their internal
  representation, which is considerably faster than the other mesh formats. The
  :ref:`bitmap <texture-bitmap>` texture plugin loads BC4, BC5, and BC7
  block-compressed textures from containers produced by the ``mitsuba.pack_tex``
  script, which the ``cuda`` and ``metal`` variants sample directly using the
  hardware texture units. This shrinks the GPU memory footprint of 8-bit
  textures by a factor of 4 to 8. The :py:class:`mitsuba.PackedFile` class
  implements a container for this new format. The ``serialized`` plugin continues to read the
  legacy ``.serialized`` format, but ``write_serialized()`` was replaced by
  :py:meth:`write_packed() <mitsuba.Mesh.write_packed>`.
  (commits `f524ba <https://github.com/mitsuba-renderer/mitsuba3/commit/f524ba879935e5b6364f43619fa4122bcbc41233>`__,
  `23415c <https://github.com/mitsuba-renderer/mitsuba3/commit/23415c5620fd7d58a92503dac5406d36fa564acb>`__,
  `1ee9c0 <https://github.com/mitsuba-renderer/mitsuba3/commit/1ee9c08f13912ed7c36382d5332b18faaa9b7c51>`__).

- **Ray visibility and null surfaces**. Shapes and emitters accept a
  ``visibility`` property with the following possible values and
  interpretations
  (PR `#1961 <https://github.com/mitsuba-renderer/mitsuba3/pull/1961>`__,
  commit `a1d1a1 <https://github.com/mitsuba-renderer/mitsuba3/commit/a1d1a1d0ba068ee0cf0a2b019a5f1f76681838f9>`__):

  - ``all``: the object is unconditionally visible. This is the default.

  - ``primary``: the object is visible to primary rays (i.e., to sensors)
    and *invisible* to secondary rays (shadow rays, indirect reflection).
    This is useful to effectively remove glass windows and improve direct
    illumination sampling strategies in interior scenes.

  - ``secondary``: the object is *invisible* to primary rays (i.e., to
    sensors) and visible to secondary rays (shadow rays, indirect
    reflection). This is useful to place invisible area lights into a
    scene.

  - ``hidden``: the object exists but is not observed by regular rays. This
    could be useful for implementing measurement surfaces (e.g. irradiance
    sensors) or to add a special type of geometry that is only found via
    explicit :py:attr:`RayMask.All <mitsuba.RayMask.All>` queries performed by a
    custom integrator.

  ⚠️ **WARNING** ⚠️: This is an **API-breaking change**. Several functions and
  types gained ``ray_mask`` arguments in the position that ``active`` used to
  occupy. In Python, ``ray_mask`` and the arguments after it are keyword-only,
  so existing code that passes ``active`` positionally raises a ``TypeError``.

  .. code-block:: python

      # Before
      scene.ray_intersect(ray, ray_flags, coherent, active)
      scene.ray_intersect(ray, ray_flags, coherent, reorder, reorder_hint, reorder_hint_bits, active)
      scene.ray_intersect_preliminary(ray, coherent, active)
      scene.ray_test(ray, coherent, active)
      si.emitter(scene, active)

      # After
      scene.ray_intersect(ray, ray_flags, coherent=False, ray_mask=mi.RayMask.Secondary,
                          active=True, reorder=False, reorder_hint=0, reorder_hint_bits=0)
      scene.ray_intersect_preliminary(ray, coherent=False, ray_mask=..., active=True,
                                      reorder=False, reorder_hint=0, reorder_hint_bits=0)
      scene.ray_test(ray, coherent, ray_mask=..., active=True)
      si.emitter(scene, ray_mask=..., active=True)
      mi.DirectionSample3f(scene, si, ref, ray_mask=...)

  Integrators should trace camera rays with :py:attr:`mi.RayMask.Primary
  <mitsuba.RayMask.Primary>` and all other rays with the default
  :py:attr:`mi.RayMask.Secondary <mitsuba.RayMask.Secondary>`.

- Surfaces with a null BSDF component (:ref:`null <bsdf-null>`, :ref:`mask
  <bsdf-mask>`, :ref:`thindielectric <bsdf-thindielectric>`, etc.) no longer
  occlude shadow rays and no longer count as path vertices, which enables
  emitter sampling through foliage, thin dielectrics with a single sheet of
  glass, etc. New functions :py:meth:`Scene.ray_test_tr()
  <mitsuba.Scene.ray_test_tr>` and :py:meth:`Scene.ray_intersect_tr()
  <mitsuba.Scene.ray_intersect_tr>` generalize the existing shadow ray test and
  ray tracing queries, while skipping null BSDF surfaces and returning the
  associated transmittance. BSDFs that advertise :py:attr:`BSDFFlags.Null
  <mitsuba.BSDFFlags.Null>` must implement :py:meth:`BSDF.eval_null()
  <mitsuba.BSDF.eval_null>`, since shadow rays now evaluate it.
  (PR `#1961 <https://github.com/mitsuba-renderer/mitsuba3/pull/1961>`__).

- **Ray epsilon**. Rays spawned from a surface must be offset by a small
  distance to avoid self-intersection. Mitsuba previously used a fixed fraction
  (1500 ULP) of the largest coordinate magnitude and an even larger fraction
  (15000 ULP) for the far end of shadow rays. These are 2-3 orders of
  magnitude larger than what the backends actually require in practice (~1-8
  ULP), which introduces light leaks and breaks ray tracing of small scenes or
  closely spaced surfaces.

  Shapes now explicitly bound the rounding error of their intersections via new
  fields :py:attr:`Interaction3f.p_err <mitsuba.Interaction3f.p_err>` and
  :py:attr:`PositionSample3f.p_err <mitsuba.PositionSample3f.p_err>` which are
  used for ray tracing. The bounds are close to the hardware's actual needs and
  adapt to the scene scale and the surface orientation.
  (PR `#1962 <https://github.com/mitsuba-renderer/mitsuba3/pull/1962>`__).

- **Analytic shape fixes**. A thorough review pass over all analytic shapes
  resolved numerical issues in ray-intersection and directional sampling
  routines. It also addressed inconsistent handling of ray flags, mirroring
  transformations, the ``flip_normals`` flag, and inconsistencies between
  ray intersection and parameterization routines.
  (PR `#1965 <https://github.com/mitsuba-renderer/mitsuba3/pull/1965>`__).

- **Python integration**. Scenes can now bundle custom Python plugins
  (e.g., light sources, shapes, etc.) and import them with ``<import>`` tags
  from scene XML files. See the
  :ref:`documentation <sec-python-extensions>` for details.
  (commit `ff29c8 <https://github.com/mitsuba-renderer/mitsuba3/commit/ff29c83e11068214ccdc6d31491711aece232ca0>`__).

  A new Python-based command line application (``python -m mitsuba <...>``)
  behaves identically to the previously existing ``mitsuba`` C++ binary and can
  process scenes with custom Python extensions. When Mitsuba is installed through :monosp:`pip`,
  the ``mitsuba`` command refers to this Python version.
  (commit `00c907 <https://github.com/mitsuba-renderer/mitsuba3/commit/00c9075c14b33c9be428c73dd0ec406b34b20310>`__).

- **Textured area emitters** are now uniformly sampled by default, as the
  importance sampling routine was very expensive and had numerous drawbacks.
  To importance sample the texture, set the ``sample_texture`` parameter.
  (commit `22113b <https://github.com/mitsuba-renderer/mitsuba3/commit/22113b8b10500930e5a686cbd426680999268269>`__).

- **Quadrature routines moved to Dr.Jit**. The ``mitsuba.quad`` submodule and
  the ``mitsuba/core/quad.h`` header were moved to Dr.Jit (``drjit.quad``, C++:
  ``drjit/quad.h``).
  (commit `fd9c9c <https://github.com/mitsuba-renderer/mitsuba3/commit/fd9c9ceb38deb511a5c3f8479c8b14c0b552167e>`__).

- **Features for denoising**. The BSDF interface was redesigned to provide the
  feature images needed by denoisers like OIDN or DLSS. The new method
  :py:meth:`BSDF.eval_features() <mitsuba.BSDF.eval_features>` returns a
  :py:class:`BSDFFeatures3f <mitsuba.BSDFFeatures3f>` record with everything
  that such a feature pass requires. The :ref:`aov <integrator-aov>` integrator
  exposes the albedo components and the roughness as new AOV types.
  (commits `5f0eb1 <https://github.com/mitsuba-renderer/mitsuba3/commit/5f0eb1a9f2b0b370b19c122d73fc0bed5b89fe38>`__,
  `24bd20 <https://github.com/mitsuba-renderer/mitsuba3/commit/24bd20b006dcc8779eabada2af1aa0cf92d452a8>`__).

  ⚠️ This method replaces ``BSDF.eval_diffuse_reflectance()`` and
  ``BSDF.sh_frame()``.

- **Ray flags**. The :py:class:`RayFlags <mitsuba.RayFlags>` enumeration was
  crunched to simplify the shape implementations.
  (PR `#1924 <https://github.com/mitsuba-renderer/mitsuba3/pull/1924>`__).

  ⚠️ Code that uses the previous flags must be updated as follows.

  ============================================ ================================
  Before                                       After
  ============================================ ================================
  ``Empty``                                    ``Minimal``
  ``UV``, ``dPdUV``, ``ShadingFrame``          ``Shading``
  ``dNSdUV``                                   ``Shading | NormalPartials``
  ``dNGdUV``                                   removed
  ``All``                                      ``Default``
  ``AllNonDifferentiable``                     ``Default | DetachShape``
  ============================================ ================================

- **Removal of ray differentials**. Ray differentials were completely removed and
  replaced by *ray cones* (see the next point). This means that API such as the
  ``RayDifferential3f`` type, ``Sensor.sample_ray_differential()``, the
  ``si.duv_dx`` and ``si.duv_dy`` fields along with ``si.compute_uv_partials()``
  and ``si.has_uv_partials()``, the ``BSDFFlags.NeedsDifferentials`` flag, and
  the ``duv_dx``/``duv_dy`` AOVs is no longer available.
  (commit `198499 <https://github.com/mitsuba-renderer/mitsuba3/commit/198499b5c242cd2eb7258a5568bc9cf717c43d4e>`__).

- **Ray cones**. Sensors now attach a *ray cone* to each
  camera ray, which is projected onto the surface to obtain a UV-space footprint
  (:py:attr:`si.footprint <mitsuba.SurfaceInteraction3f.footprint>`). The
  :ref:`bitmap <texture-bitmap>` texture uses it in the new ``trilinear`` and
  ``anisotropic`` filter modes. Filtering currently only affects directly
  visible surfaces.
  (PR `#1964 <https://github.com/mitsuba-renderer/mitsuba3/pull/1964>`__).

  .. figure:: ../resources/data/docs/images/textures/bitmap_filtering.svg
      :width: 100%
      :alt: Checkerboard plane rendered with different texture filter modes

      Checkerboard rendered with 1 sample per pixel using the ``bilinear``,
      ``trilinear``, and ``anisotropic`` filter modes. The right half of each
      image shows a converged reference.

- **Textures**:

  - The new :ref:`math <texture-math>` texture evaluates a user-provided
    expression that can combine an arbitrary number of input textures. The
    following example removes half of the saturation from an image and darkens
    the result using a second texture.
    (PR `#1944 <https://github.com/mitsuba-renderer/mitsuba3/pull/1944>`__).

    .. code-block:: xml

        <texture type="math">
            <string name="expr" value="lerp(luminance(in[0]), in[0], 0.5) * in[1]"/>
            <texture type="bitmap" name="in0">
                <string name="filename" value="wood.jpg"/>
            </texture>
            <texture type="bitmap" name="in1">
                <string name="filename" value="dirt.jpg"/>
            </texture>
        </texture>

  - The new :ref:`lut <texture-lut>` texture transforms another texture using a
    lookup table, for example to apply a color map or a tone curve.
    (commit `243d56 <https://github.com/mitsuba-renderer/mitsuba3/commit/243d56cd25e98f3655612ba22550399c7f7f6902>`__).

- **Shapes**:

  - The new :ref:`displace <shape-displace>` shape displaces the vertices of a
    nested mesh using a height texture.
    (commit `c62721 <https://github.com/mitsuba-renderer/mitsuba3/commit/c62721b34fbf143840070502e0d342e300732bfc>`__).

  - The :ref:`linearcurve <shape-linearcurve>` and :ref:`bsplinecurve
    <shape-bsplinecurve>` shapes can load curves from :ref:`.packed files
    <sec-packed-curve>`.
    (commit `f04ea5 <https://github.com/mitsuba-renderer/mitsuba3/commit/f04ea5f7417e4e5f46f690600d23e24bb37c1837>`__).

  - :py:meth:`Mesh.parts() <mitsuba.Mesh.parts>` and :py:meth:`Mesh.find_part()
    <mitsuba.Mesh.find_part>` provide information about the original meshes that
    were combined into a merged mesh.
    (commit `e25f24 <https://github.com/mitsuba-renderer/mitsuba3/commit/e25f24c676d66bb5de188942dade0d988c7336e8>`__).

  - Compatible meshes within a shape group are now merged automatically.
    (commit `fa378a <https://github.com/mitsuba-renderer/mitsuba3/commit/fa378a6885b1d82bd186bce37de74931c25c5b1e>`__).

  - GPU acceleration data structures are now compacted on the first build but
    not when they are rebuilt later (e.g., in differentiable rendering). Set
    ``compact_accel`` (formerly ``compact_acceleration_structures``) to override.
    (commit `b8022d <https://github.com/mitsuba-renderer/mitsuba3/commit/b8022d707f976772ac9063fa890ad13b4cfe11af>`__).

- **Post-processing filters**. The new :py:class:`PostProcess
  <mitsuba.PostProcess>` plugin type (XML tag ``<postprocess>``) implements
  image-space operations such as film response curves, bloom, or white
  balancing. Films accept any number of post-processing filters and apply them
  in sequence when developing the image. Pass ``postprocess=False`` to
  :py:func:`mi.render() <mitsuba.render>`, :py:meth:`Film.develop()
  <mitsuba.Film.develop>`, or :py:meth:`Film.bitmap() <mitsuba.Film.bitmap>` to
  obtain the unprocessed image.
  (commit `c1a1b6 <https://github.com/mitsuba-renderer/mitsuba3/commit/c1a1b63e448af55adc955b1610a282ae214bf5f5>`__).

- **Integrators**:

  - The :ref:`path <integrator-path>`, :ref:`volpath <integrator-volpath>`, and
    :ref:`volpathmis <integrator-volpathmis>` integrators accept
    ``clamp_direct`` and ``clamp_indirect`` parameters that limit the magnitude
    of path contributions. This suppresses fireflies at the cost of some energy
    loss.
    (commit `38973e <https://github.com/mitsuba-renderer/mitsuba3/commit/38973ed6fffa5940c14d977968bb6f0c9c0b0602>`__).

  - The :ref:`aov <integrator-aov>` integrator evaluates nested integrators and
    AOVs along the same camera rays, which removes spurious noise when using
    reconstruction filters other than the box filter. It also no longer renders
    the RGB image twice.
    (PR `#1921 <https://github.com/mitsuba-renderer/mitsuba3/pull/1921>`__,
    commit `3ca502 <https://github.com/mitsuba-renderer/mitsuba3/commit/3ca5026021f7809ecc59d7eee2623691d73eef04>`__,
    contributed by `Delio Vicini
    <https://github.com/dvicini>`__).

  - :py:meth:`Integrator.render() <mitsuba.Integrator.render>` accepts a
    ``profile=True`` argument to log timing information.
    (commit `b9f526 <https://github.com/mitsuba-renderer/mitsuba3/commit/b9f5267e5066e5805c8f31fd8a52c8663430093c>`__).

  - Rendering with a box filter no longer needs a separate weight channel.
    (commit `94d905 <https://github.com/mitsuba-renderer/mitsuba3/commit/94d905a1fbd0e4cbcfe9c1fb2640d52f1daecbb8>`__).

- **Sensors**:

  - All :ref:`sensors <sec-sensors>` accept a new ``jitter`` parameter. Setting it
    to ``false`` sends camera rays through the pixel centers.
    (commit `7fbedf <https://github.com/mitsuba-renderer/mitsuba3/commit/7fbedf812a5279f14f8725eb401c5ef837bf428f>`__).

  - The :ref:`thinlens <sensor-thinlens>` sensor supports principal point
    offsets like the :ref:`perspective <sensor-perspective>` sensor.
    (commit `7757fd <https://github.com/mitsuba-renderer/mitsuba3/commit/7757fd689198618ca50d4e2ad92d5a4e8212d079>`__).

- **Refractive BSDFs**. The :ref:`dielectric <bsdf-dielectric>`,
  :ref:`roughdielectric <bsdf-roughdielectric>`, and :ref:`principled
  <bsdf-principled>` BSDFs accept an ``eta_scale`` parameter. Set it to
  ``false`` to disable the scaling of transmitted radiance by the squared ratio
  of the refractive indices, which matches the behavior of several production
  renderers.
  (commit `99dbc4 <https://github.com/mitsuba-renderer/mitsuba3/commit/99dbc4f440ab0e4506904b362a054e20abe0c8f9>`__).

- **Plugin packages**. Mitsuba automatically discovers installed Python
  packages that declare an entry point in the ``mitsuba`` group and makes their
  plugins available without an explicit import. See the :ref:`documentation
  <sec-distributing-plugins>` for details.
  (PR `#1943 <https://github.com/mitsuba-renderer/mitsuba3/pull/1943>`__).

- **Bug fixes**:

  - :ref:`principled <bsdf-principled>` BSDF: fixed the cosine factors and the
    Fresnel term of the clearcoat lobe. The clearcoat highlight was previously
    four times too bright at normal incidence and too dim at grazing angles,
    which means that renderings using this lobe will change. The sheen lobe no
    longer disappears when the diffuse lobe is inactive, sampled lobes report
    the correct component index, and parameter updates handle ``eta=1``
    correctly.
    (PR `#1951 <https://github.com/mitsuba-renderer/mitsuba3/pull/1951>`__).

  - :ref:`twosided <bsdf-twosided>` BSDF: fixed light leaks caused by shading
    normals that are tilted away from the viewer.
    (PR `#1969 <https://github.com/mitsuba-renderer/mitsuba3/pull/1969>`__,
    commit `b35d14 <https://github.com/mitsuba-renderer/mitsuba3/commit/b35d146952b059b476d126d03ca7aa02297a43cc>`__,
    contributed by `Mattéo Santini <https://github.com/matttsss>`__).

  - :ref:`bumpmap <bsdf-bumpmap>` BSDF: fixed the orientation of the perturbed
    shading frame.
    (commit `ce9fa3 <https://github.com/mitsuba-renderer/mitsuba3/commit/ce9fa37acd769df57809a7ba8a765423aabfd3ef>`__).

  - :ref:`bitmap <texture-bitmap>` texture: fixed the direction of the texture
    gradient on non-square images with a rotated or sheared ``to_uv`` transform.
    (commit `35412a <https://github.com/mitsuba-renderer/mitsuba3/commit/35412ae00b9f408ed94be5ac9b6918d58caa0e20>`__).

  - :ref:`checkerboard <texture-checkerboard>` texture: made ``eval_1()``
    consistent with ``eval_3()``.
    (commit `ff27ba <https://github.com/mitsuba-renderer/mitsuba3/commit/ff27ba6a5319b5c05042050f42699cfbb27e851b>`__).

  - :ref:`envmap <emitter-envmap>` emitter: updates of the ``scale`` parameter
    are no longer ignored in frozen functions.
    (PR `#1966 <https://github.com/mitsuba-renderer/mitsuba3/pull/1966>`__,
    contributed by `Philippe Weier
    <https://github.com/WeiPhil>`__).

  - :ref:`bsplinecurve <shape-bsplinecurve>` shape: fixed out-of-bounds segment
    indices when a frozen function is replayed with a different number of
    segments, and disabled the end caps in the Metal backend.
    (PR `#1928 <https://github.com/mitsuba-renderer/mitsuba3/pull/1928>`__,
    contributed by
    `Lukas Lipp <https://github.com/fknfilewalker>`__).

  - Meshes and instances: fixed the shading normal partials :py:attr:`si.dn_du
    <mitsuba.SurfaceInteraction3f.dn_du>` and :py:attr:`si.dn_dv
    <mitsuba.SurfaceInteraction3f.dn_dv>`. Meshes also handle degenerate
    interpolated normals and faces without UV area.
    (PR `#1924 <https://github.com/mitsuba-renderer/mitsuba3/pull/1924>`__,
    commits `1993fb <https://github.com/mitsuba-renderer/mitsuba3/commit/1993fbb98af3e5e0225e0929a3e7dbada9f4e697>`__,
    `b4b837 <https://github.com/mitsuba-renderer/mitsuba3/commit/b4b8378b1698a4fefbdf439c4aebc6298abc3c8c>`__).

  - :ref:`perspective <sensor-perspective>` sensor:
    :py:meth:`projection_transform()
    <mitsuba.ProjectiveCamera.projection_transform>` now accounts for the
    principal point offset.
    (commit `27fad8 <https://github.com/mitsuba-renderer/mitsuba3/commit/27fad8ee072b96aa9b99e142057ede86fb34ad36>`__).

  - Differentiable integrators: fixed the weighting of AOVs in the forward and
    backward passes.
    (PR `#1926 <https://github.com/mitsuba-renderer/mitsuba3/pull/1926>`__,
    contributed by `Lukas Lipp
    <https://github.com/fknfilewalker>`__).

  - :ref:`path <integrator-path>` integrator: BSDF evaluations are now masked on
    the last bounce.
    (PR `#2000 <https://github.com/mitsuba-renderer/mitsuba3/pull/2000>`__,
    contributed by `Delio Vicini
    <https://github.com/dvicini>`__).

  - :py:class:`Bitmap <mitsuba.Bitmap>`: fixed invalid reads when detecting the
    format of very short streams
    (PR `#2002 <https://github.com/mitsuba-renderer/mitsuba3/pull/2002>`__,
    contributed by `Delio Vicini
    <https://github.com/dvicini>`__), and added support for construction from
    read-only arrays
    (PR `#1971 <https://github.com/mitsuba-renderer/mitsuba3/pull/1971>`__,
    contributed by `Jérémy Riviere
    <https://github.com/Poupine>`__). :py:meth:`Bitmap.write()
    <mitsuba.Bitmap.write>` no longer truncates an existing file when the output
    format is not recognized.
    (commit `d6cbe7 <https://github.com/mitsuba-renderer/mitsuba3/commit/d6cbe74f7c44a3579d4de9991bc19895016816d1>`__).

  - :py:class:`SceneParameters <mitsuba.SceneParameters>`: assigning a value
    with a different shape is no longer mistaken for a redundant update.
    (PR `#1955 <https://github.com/mitsuba-renderer/mitsuba3/pull/1955>`__,
    contributed by `Delio Vicini <https://github.com/dvicini>`__).

  - Fixed the Python bindings of :py:class:`BoundingSphere3f
    <mitsuba.BoundingSphere3f>` and of ray intersections with bounding boxes.
    (PRs `#1948 <https://github.com/mitsuba-renderer/mitsuba3/pull/1948>`__,
    `#1949 <https://github.com/mitsuba-renderer/mitsuba3/pull/1949>`__,
    contributed by `Delio Vicini <https://github.com/dvicini>`__).

  - Scene loading: fixed race conditions in the file resolver, stack overflows,
    and an excessive number of open files when loading large scenes in parallel.
    ``<path>`` tags no longer affect scenes that are loaded subsequently, and
    relocating a scene in place no longer destroys its input files.
    (commits `2cc55d <https://github.com/mitsuba-renderer/mitsuba3/commit/2cc55d7e5180d09b7a7d6dbe1967a8043dc3ebec>`__,
    `c594c2 <https://github.com/mitsuba-renderer/mitsuba3/commit/c594c2ae3570e9ebdd4f3c1b9451a6dbca2f9090>`__,
    `7e4036 <https://github.com/mitsuba-renderer/mitsuba3/commit/7e4036609427039cf60128d65b6ed6b93d85c3fa>`__,
    `dbfc6b <https://github.com/mitsuba-renderer/mitsuba3/commit/dbfc6bb1bff39fe66cfab1392fdb61928825308a>`__,
    `a517c9 <https://github.com/mitsuba-renderer/mitsuba3/commit/a517c9fb483b58b25e886e99a0d5334227d85aea>`__).

  - Embree: shape groups are now built at the same quality level as the
    top-level scene.
    (commit `aa0150 <https://github.com/mitsuba-renderer/mitsuba3/commit/aa01500f57770a4ef0b067693cae08b3e8a2ac73>`__).

Mitsuba 3.9.1
-------------
*August 7, 2026*

- Upgrade to `Dr.Jit 1.5.0
  <https://github.com/mitsuba-renderer/drjit/releases/tag/v1.5.0>`__ and
  nanobind 2.14.0.

  ⚠️ :py:func:`dr.minimum() <drjit.minimum>` and :py:func:`dr.maximum()
  <drjit.maximum>` now propagate NaNs, while the new :py:func:`dr.fmin()
  <drjit.fmin>` and :py:func:`dr.fmax() <drjit.fmax>` suppress them.
  :py:func:`dr.clip() <drjit.clip>` follows the same convention. Code that
  relied on ``dr.maximum(x, 0)`` to sanitize NaNs must switch to
  ``dr.fmax()``. See the `Dr.Jit changelog
  <https://drjit.readthedocs.io/en/latest/changelog.html>`__ for the
  remaining changes. (commit `b46a13 <https://github.com/mitsuba-renderer/mitsuba3/commit/b46a1307e2a685e312ff545d14e274df8a62570c>`__).

- **Metal backend**:

  - Fixed a race condition during parallel scene loading, where computation
    performed by the main thread was not yet committed to the Metal queue when
    other threads read it. (commit `5f090a <https://github.com/mitsuba-renderer/mitsuba3/commit/5f090a15fdfba7630783b176006ded645f78c15d>`__).

  - Removed a stale ``world_space_data`` tag from the intersection shaders and
    rebuilt the ``.metallib``. (commits `5a9d41 <https://github.com/mitsuba-renderer/mitsuba3/commit/5a9d41249c19980f565f916a64cb5c7f5e93264c>`__,
    `c36933 <https://github.com/mitsuba-renderer/mitsuba3/commit/c369336b4ac5afa20374d186a739fcdd30da570e>`__,
    contributed by `Boris Zhestiankin <https://github.com/zhestyatsky>`__).

- **Textures and bitmaps**:

  - Added ``Bitmap::pad_to()``, which fixes the preparation of ``uint8``
    textures. (commit `d4f015 <https://github.com/mitsuba-renderer/mitsuba3/commit/d4f015b38d2a2992ad58bc985c9a882c05142a42>`__,
    contributed by `Christian Döring <https://github.com/DoeringChristian>`__).

  - The :ref:`envmap <emitter-envmap>` emitter now pads environment maps to a
    minimum size. (commit `4f3339 <https://github.com/mitsuba-renderer/mitsuba3/commit/4f3339d47815674e4fea748a2c55c4f9626ed5e0>`__,
    contributed by `Delio Vicini <https://github.com/dvicini>`__).

  - The :ref:`bitmap <texture-bitmap>` texture no longer warns about 1×1 pixel
    images. (commit `3f00b7 <https://github.com/mitsuba-renderer/mitsuba3/commit/3f00b72372a24d0811a56186f137a817c9174f1f>`__).

- **Differential geometry**. Two shapes reported tangent vectors that were
  inconsistent with their own UV parameterization:

  - Meshes without vertex texture coordinates report barycentric coordinates in
    ``si.uv``. The associated ``si.dp_du`` and ``si.dp_dv`` previously held an
    arbitrary orthonormal basis and now match that parameterization. This
    changes the shading frame of such meshes, which is observable with
    anisotropic BSDFs. (commit `886077 <https://github.com/mitsuba-renderer/mitsuba3/commit/886077b6ec814a57303d80e17185103495062130>`__).

  - The :ref:`disk <shape-disk>` shape reports ``si.uv = (r, phi/(2*pi))``. Its
    ``dp_dv`` was missing a factor of ``2*pi*r``, and ``eval_parameterization()``
    used a concentric instead of a polar map. (commit `e6d34f <https://github.com/mitsuba-renderer/mitsuba3/commit/e6d34f89d90f9363973e9a82c1fa626c1ede07ca>`__).

- Fixed a numerical issue in the :ref:`hair <bsdf-hair>` BSDF that could
  introduce NaNs. (commit `6e783e <https://github.com/mitsuba-renderer/mitsuba3/commit/6e783edb9729f16b15a3f01260ac3e39938fee79>`__).

- ``mi.Thread.wait_for_tasks()`` now releases the GIL. (commit `6bfb31 <https://github.com/mitsuba-renderer/mitsuba3/commit/6bfb31efe7a35bbcd7b5ea3b1771ebdba256a542>`__,
  contributed by `Delio Vicini <https://github.com/dvicini>`__).

- Added Python aliases for further Dr.Jit types (``Array0f`` through
  ``Array4f`` and their integer counterparts, the ``f8u`` texture storage
  variants, ``Philox4x32``, ``ScalarPCG32``, and ``Event``). (commit `55e8a7 <https://github.com/mitsuba-renderer/mitsuba3/commit/55e8a75a97873069ba7468eca16133f9c83cc452>`__).

- Documentation links now point to the Dr.Jit documentation. (commit `582781 <https://github.com/mitsuba-renderer/mitsuba3/commit/5827819ec6e78abac8bff6ab467cac74c90ff01b>`__,
  contributed by `Leonard Eyer <https://github.com/LeonardEyer>`__).

Mitsuba 3.9.0
-------------
*June 26, 2026*

- **Metal GPU backend**. Mitsuba now ships ``metal_*`` and ``metal_ad_*``
  variants targeting Apple Silicon GPUs with full support for Dr.Jit
  just-in-time compilation and hardware-accelerated ray tracing. The ray
  tracing core of Mitsuba was redesigned and now uses an intermediate scene
  representation to unify the various backends. (commit `b49450 <https://github.com/mitsuba-renderer/mitsuba3/commit/b494500dd04d4750294b59e5956ac0bccbe98670>`__, building
  on PR `#1874 <https://github.com/mitsuba-renderer/mitsuba3/pull/1874>`__,
  contributed by `Sebastien Speierer <https://github.com/Speierers>`__ and
  `Wenzel Jakob <https://github.com/wjakob>`__).

- **Performance improvements**. Optimizations in Mitsuba and its dependencies
  (Dr.Jit, nanobind, nanothread) improve the system's performance
  significantly. Tracing and compilation are now ~2× faster. Rendering
  performance also saw uplift depending on the used scene features.

  - **Environment maps**. The :ref:`envmap <emitter-envmap>` emitter now uses
    GPU hardware texture units for lookups. The underlying
    :py:class:`mitsuba.Hierarchical2D0` class for importance sampling
    envmaps switched to a packed memory layout and now uses vector memory
    loads to pull in data more efficiently. Scenes using environment maps
    should render noticeably faster after this change. (commits `2ad8ea <https://github.com/mitsuba-renderer/mitsuba3/commit/2ad8eaefeb79c95796fcc6196bbae6b6a0d28715>`__,
    `0179ad <https://github.com/mitsuba-renderer/mitsuba3/commit/0179ad9f28b580b15c75032afdef8036bfac7f09>`__,
    `df71f6 <https://github.com/mitsuba-renderer/mitsuba3/commit/df71f6d85de11ad2c9996d9519a0fbc2a8bccf7e>`__).

  - The ``ImageBlock`` class used for sample accumulation now uses more
    efficient vector atomics. The effect is most significant for simple scenes,
    where sample accumulation was a bottleneck. (commits `2d016b <https://github.com/mitsuba-renderer/mitsuba3/commit/2d016b5437afa41961036d99c9f5e12d9c1c3186>`__,
    `2f61f9 <https://github.com/mitsuba-renderer/mitsuba3/commit/2f61f961bb668abe34270a0c812c862a1e3eaea4>`__,
    contributed by `Lovro Nuic <https://github.com/lnuic>`__).

  - **8-bit bitmap textures**. The :ref:`bitmap <texture-bitmap>` texture now leaves
    LDR images in 8-bit precision instead of casting them to half precision,
    which conserves memory and accelerates rendering. It uses the GPU's texture
    units to fetch (and if needed, decode sRGB gamma from) stored values.

    ⚠️ Textures backed by ``uint8`` are *non-differentiable*. This could break
    existing optimizations that use LDR textures for initialization (e.g.,
    loaded from JPEGs or PNGs). Add a ``<string name="format"
    value="variant"/>`` XML or "'formt' : 'variant' dictionary attribute to
    promote them to the variant's precision. (commit `56ec0f <https://github.com/mitsuba-renderer/mitsuba3/commit/56ec0f12bc3718b8a0ac09155bae74a57feb7c57>`__).

  - **Faster tracing and code generation**. A comprehensive
    optimization pass in `Dr.Jit 1.4.0
    <https://drjit.readthedocs.io/en/latest/changelog.html>`__ made
    tracing/code generation and the Python bindings roughly **twice as fast**,
    and accelerated the :py:func:`@dr.freeze <drjit.freeze>` replay path by up
    to **~2.5×**. The latter helps realtime rendering applications
    that freeze the computation needed to produce a frame. (Dr.Jit-Core PR `#194
    <https://github.com/mitsuba-renderer/drjit-core/pull/194>`__; see the
    Dr.Jit changelog for the full list of contributing commits).

  - **Faster function calls**. Dr.Jit now generates much better code for
    indirect function calls in kernels (e.g. BSDF/emitter evaluation and
    sampling). It tightly packs call-related data into a joint buffer, loads
    it using vector memory loads, and passes arguments in registers on the
    LLVM backend. Compilation time of kernels that call a large set of
    instances was reduced as well.
    (PR `#201
    <https://github.com/mitsuba-renderer/drjit-core/pull/201>`__, commit
    `83207d <https://github.com/mitsuba-renderer/drjit-core/commit/83207d5aeeb8fab27473c606b6a71349bce4157c>`__).

  - **Faster Python bindings**. The Python bindings are now faster thanks to
    improvements in `nanobind 2.13
    <https://nanobind.readthedocs.io/en/latest/changelog.html>`__, which added
    *instance pooling* to recycle short-lived objects (1.42× faster object
    construction), alongside a faster function dispatcher and up to ~58%
    faster nd-array exchange. Dr.Jit and Mitsuba allocate large numbers of
    temporary objects while tracing and benefit from this. (nanobind PRs
    `#1366 <https://github.com/wjakob/nanobind/pull/1366>`__, `#1374
    <https://github.com/wjakob/nanobind/pull/1374>`__, `#1375
    <https://github.com/wjakob/nanobind/pull/1375>`__).

  - **Faster Image I/O**. JPEG encoding/decoding switched from the bundled
    ``libjpeg`` to `libjpeg-turbo <https://libjpeg-turbo.org/>`__.
    This makes JPEG loading 2–6× faster. (commit `c8a5fb <https://github.com/mitsuba-renderer/mitsuba3/commit/c8a5fbf1d5944cfb6ba1ad2fc54c73c22abf8c26>`__).

- The following improvements in `Dr.Jit 1.4.0 <https://drjit.readthedocs.io/en/latest/changelog.html>`__
  are also noteworthy and were motivated by the needs of differentiable
  rendering workloads in Mitsuba.

  - **Matrix multiplication for tensors**: The ``@`` operator and
    :py:func:`dr.matmul() <drjit.matmul>` now support tensors of any size and
    shape, fully replicating NumPy / PyTorch semantics (batched matrix products,
    broadcasting, matrix-vector products, inner products). They dispatch to
    efficient block-tiled GEMM kernels and are differentiable.
    (Dr.Jit commit `183dc4 <https://github.com/mitsuba-renderer/drjit/commit/183dc401a355c3190256c7948345befc2d2df41a>`__,
    Dr.Jit-Core PR `#188 <https://github.com/mitsuba-renderer/drjit-core/pull/188>`__).

  - **Reverse-mode differentiation of symbolic loops**:
    :py:func:`@dr.syntax <drjit.syntax>` ``while`` loops and
    :py:func:`dr.while_loop() <drjit.while_loop>` are now differentiable in
    reverse mode via trajectory replay. (Dr.Jit commit `2ccd7e <https://github.com/mitsuba-renderer/drjit/commit/2ccd7e40286730cec220baf189d2eea290354237>`__).

  - **NumPy-style array/tensor manipulation, sorting, and reductions**: This
    release adds a large set of NumPy-compatible routines for sorting,
    reshaping, and reindexing arrays and tensors. Sorting via
    :py:func:`dr.sort() <drjit.sort>`, :py:func:`dr.argsort() <drjit.argsort>`,
    :py:func:`dr.argmin() <drjit.argmin>`, and :py:func:`dr.argmax()
    <drjit.argmax>` is backed by an efficient GPU-accelerated multi-bit radix
    sort. New shape-manipulation helpers include :py:func:`dr.expand_dims()
    <drjit.expand_dims>`, :py:func:`dr.squeeze() <drjit.squeeze>`,
    :py:func:`dr.transpose() <drjit.transpose>`, and :py:func:`dr.swapaxes()
    <drjit.swapaxes>`. The horizontal reductions (:py:func:`dr.sum()
    <drjit.sum>`, :py:func:`dr.prod() <drjit.prod>`, :py:func:`dr.min()
    <drjit.min>`, :py:func:`dr.max() <drjit.max>`, :py:func:`dr.mean()
    <drjit.mean>`, :py:func:`dr.all() <drjit.all>`, :py:func:`dr.any()
    <drjit.any>`, :py:func:`dr.none() <drjit.none>`, :py:func:`dr.count()
    <drjit.count>`, :py:func:`dr.reduce() <drjit.reduce>`, :py:func:`dr.norm()
    <drjit.norm>`, :py:func:`dr.squared_norm() <drjit.squared_norm>`) now mirror
    NumPy more closely by accepting a ``keepdims`` flag with full tensor
    support, and the new :py:func:`dr.var() <drjit.var>` and :py:func:`dr.std()
    <drjit.std>` round out the family. (Dr.Jit PRs `#496
    <https://github.com/mitsuba-renderer/drjit/pull/496>`__, `#493
    <https://github.com/mitsuba-renderer/drjit/pull/493>`__).

  - **Generalized convolution and resampling**: :py:func:`dr.convolve()
    <drjit.convolve>` now also handles discrete filter kernels, with a new
    ``boundary`` parameter (also on :py:func:`dr.resample() <drjit.resample>`).
    (Dr.Jit commit `00b40a <https://github.com/mitsuba-renderer/drjit/commit/00b40a6e873abf2031ed7e11fc19f505b96ec383>`__).

  - **Redesigned** :py:mod:`drjit.nn` **API and Muon optimizer**: The neural
    network library now also accepts regular tensors as inputs, exposes a
    cleaner ``opt.update(net)`` / ``net.update(opt)`` interface, and a
    differentiable :py:func:`nn.pack() <drjit.nn.pack>`. New
    :py:class:`dr.opt.Muon <drjit.opt.Muon>` optimizer for 2D hidden weights.
    (Dr.Jit commits `39f3ee <https://github.com/mitsuba-renderer/drjit/commit/39f3ee5ee35ebeb2b1bdbc8829f1e80a950f549f>`__,
    `d205c1 <https://github.com/mitsuba-renderer/drjit/commit/d205c1d4dd57870a54eff0875c2e336a99191317>`__).

- **Just-in-Time compiler for data structure conversoin**: Mitsuba now depends on
  `struct-jit <https://github.com/mitsuba-renderer/struct-jit>`__,
  a tiny patch-based just-in-time compiler that can convert a sequence
  of records (e.g., mesh vertices, bitmap pixels) from one format to another
  while reordering or changing the precision of fields, Gamma en/de-coding,
  dithering, etc. It targets ``x86_64`` / ``aarch64`` and replaces the former
  ``asmjit`` dependency and ``Struct`` class that were used for the same purpose but only had a working implementation for Intel processors.
  (commit `06713c <https://github.com/mitsuba-renderer/mitsuba3/commit/06713ce2dfd468a63fc2b169c29a6de18a15e9d2>`__).

- **Miscellaneous**:

  - The :ref:`spot <emitter-spot>` emitter now exposes its beam parameters
    through ``mi.traverse()``. (commit `e0afc5 <https://github.com/mitsuba-renderer/mitsuba3/commit/e0afc5f8110d9e99cb4f4f8cdaa87b342c8852dc>`__,
    contributed by `Delio Vicini <https://github.com/dvicini>`__).
  - The ray loader now supports mini-batch training. (PR `#1655
    <https://github.com/mitsuba-renderer/mitsuba3/pull/1655>`__,
    contributed by `Ziyi Zhang <https://github.com/ziyi-zhang>`__).
  - Added the ``AdamW`` optimizer to the ``optimizers.py`` imports.
    (PR `#1878 <https://github.com/mitsuba-renderer/mitsuba3/pull/1878>`__,
    contributed by `Ziyi Zhang <https://github.com/ziyi-zhang>`__).
  - Improved type-checking stubs. (commits `9ce3e5 <https://github.com/mitsuba-renderer/mitsuba3/commit/9ce3e5fe4f8aa4ec5320c6b9993210c78f7f46f2>`__,
    `906736 <https://github.com/mitsuba-renderer/mitsuba3/commit/9067366f4e7d398a2971efd46ec63944264dfb27>`__,
    contributed by `Philippe Weier <https://github.com/WeiPhil>`__).
  - The ``dr::Texture``
    ``eval*`` API now returns Dr.Jit arrays by value, which involved changes in Dr.Jit and Mitsuba.
    (commit `44f194 <https://github.com/mitsuba-renderer/mitsuba3/commit/44f1942c4bf2567c023f22fb9e9f182a49e41103>`__).

- **Bug fixes**:

  - Fixed a regression that disabled parallel loading of leaf scene nodes. (commit `502a82 <https://github.com/mitsuba-renderer/mitsuba3/commit/502a8257a298be0b1fa81c047b3a2a2088c5cde8>`__,
    contributed by `Delio Vicini <https://github.com/dvicini>`__).
  - Fixed side-effect processing. (commit `b9440e <https://github.com/mitsuba-renderer/mitsuba3/commit/b9440e8254670cd9f8698299c3a23c6baa5f2fe3>`__,
    contributed by `Delio Vicini <https://github.com/dvicini>`__).
  - Fixed integer overflow issues. (commit `575b6c <https://github.com/mitsuba-renderer/mitsuba3/commit/575b6c46645e46a024545767091c223269817bbe>`__,
    contributed by `Thomas Auzinger <https://github.com/ThomasAuzinger>`__).
  - Fixed the OptiX ``sdfgrid`` shape for non-cubical domains. (commit
    `64175b <https://github.com/mitsuba-renderer/mitsuba3/commit/64175bb5fb06c1f2635d3393d047dda4f2421003>`__).
  - Fixed the command line executable for scalar variants. (commit `a58d49 <https://github.com/mitsuba-renderer/mitsuba3/commit/a58d4924ced99d3a6d54392780e5d13c089b42a7>`__,
    contributed by `Nicolas Roussel <https://github.com/njroussel>`__).
  - ``ImageBlock`` now considers the active mask in scalar backends. (commit
    `5f9f84 <https://github.com/mitsuba-renderer/mitsuba3/commit/5f9f842d0f3852a986c7bf4c37382e557a25c757>`__,
    contributed by `Tobias Jüterbock <https://github.com/tjueterb>`__).
  - Upgraded the bundled ``nanobind`` dependency. (commit `21279f <https://github.com/mitsuba-renderer/mitsuba3/commit/21279f6e967b874f990a1eeed41b1f32be1bceaa>`__).
  - Various compilation fixes for MSVC and GCC. (commits `f57303 <https://github.com/mitsuba-renderer/mitsuba3/commit/f5730379ff5390a2507daf9f4ff95fed26fec5df>`__,
    `25fcd8 <https://github.com/mitsuba-renderer/mitsuba3/commit/25fcd89f500f4e0c2f5ebf390a5c91d98509ada5>`__,
    `4bf6f1 <https://github.com/mitsuba-renderer/mitsuba3/commit/4bf6f10d9914aea934700ac1b45b560fc3f0a8ae>`__).


Mitsuba 3.8.0
-------------
*February 23, 2026*

- Upgrade Dr.Jit to version `1.3.1
  <https://github.com/mitsuba-renderer/drjit/releases/tag/v1.3.1>`__. This
  release brings several important improvements and bug fixes:

  - **Atomic scatter operations**: New :py:func:`dr.scatter_cas()
    <drjit.scatter_cas>` (atomic compare-and-swap) and
    :py:func:`dr.scatter_exch() <drjit.scatter_exch>` (atomic exchange)
    operations mapping to native PTX instructions on the CUDA backend.
  - **AdamW optimizer**: New :py:class:`dr.opt.AdamW <drjit.opt.AdamW>`
    optimizer with built-in weight decay, and **AMSGrad** support for both
    Adam and AdamW.
  - **Oklab color space conversion**: New
    :py:func:`dr.linear_srgb_to_oklab() <drjit.linear_srgb_to_oklab>` and
    :py:func:`dr.oklab_to_linear_srgb() <drjit.oklab_to_linear_srgb>` for
    perceptually uniform color space conversion.

  The remainder lists Mitsuba-specific additions.

- **Improvements**:

  - New **conditional 1D distributions** (``ConditionalRegular1D`` and
    ``ConditionalIrregular1D``) for efficient conditional probability
    computations, including lazy CDF computation and a traversable interface.
    (PR `#1725
    <https://github.com/mitsuba-renderer/mitsuba3/pull/1725>`__,
    contributed by `Miguel Crespo <https://github.com/mcrescas>`__).
  - The ``pplastic`` (polarized plastic) BSDF now supports **spatially varying
    roughness and index of refraction** through texture parameters.
    (PR `#1843
    <https://github.com/mitsuba-renderer/mitsuba3/pull/1843>`__,
    contributed by `Guillermo Enguita Lahoz <https://github.com/genguita>`__).
  - Significant **sunsky emitter optimizations**: more efficient internal memory
    reads and a faster importance sampling strategy.
    (PRs `#1768 <https://github.com/mitsuba-renderer/mitsuba3/pull/1768>`__,
    `#1800 <https://github.com/mitsuba-renderer/mitsuba3/pull/1800>`__,
    contributed by `Mattéo Santini <https://github.com/matttsss>`__).
  - Improved **function freezing support** across many Mitsuba components:
    ``ellipsoids``/``ellipsoidsmesh`` shapes, ``batch`` sensor, ``hdrfilm``,
    and 1D/2D distribution classes.
    (PRs `#1791
    <https://github.com/mitsuba-renderer/mitsuba3/pull/1791>`__,
    `#1816 <https://github.com/mitsuba-renderer/mitsuba3/pull/1816>`__,
    contributed).
  - **Ellipsoids bounding box computation** can now be done on the JIT backend,
    significantly speeding up scene setup.
    (PR `#1838
    <https://github.com/mitsuba-renderer/mitsuba3/pull/1838>`__,
    contributed by `Sebastien Speierer <https://github.com/Speierers>`__).
  - Added a JIT-enabled version of ``Mesh::build_directed_edges()``.
    (PR `#1760
    <https://github.com/mitsuba-renderer/mitsuba3/pull/1760>`__).
  - Parser optimization: avoid re-checking visited nodes for cycles during
    scene loading. (PR `#1842
    <https://github.com/mitsuba-renderer/mitsuba3/pull/1842>`__,
    contributed by `Vincent Leroy <https://github.com/leroyvn>`__).
  - ``ShapeGroup`` now caches ``parameters_grad_enabled()`` to avoid repeated
    checks. (commit `925f36 <https://github.com/mitsuba-renderer/mitsuba3/commit/925f36ecbdc10b6034033393388e35e2e8c546a6>`__,
    contributed by `Vincent Leroy <https://github.com/leroyvn>`__).
  - Added wheels for **Python 3.14** and **Linux ARM** (``aarch64``).
    (PR `#1807
    <https://github.com/mitsuba-renderer/mitsuba3/pull/1807>`__,
    contributed by `Merlin Nimier-David <https://merlin.nimierdavid.fr>`__).
  - Updated minimum Python version to **3.9**.
    (PR `#1814
    <https://github.com/mitsuba-renderer/mitsuba3/pull/1814>`__,
    contributed by `Delio Vicini <https://github.com/dvicini>`__).
  - Include child properties in ``Mesh::to_string()`` output.
    (PR `#1811
    <https://github.com/mitsuba-renderer/mitsuba3/pull/1811>`__,
    contributed by `OscarLin <https://github.com/dongclin>`__).

- **Bug fixes**:

This list is not exhaustive:
  - Fixed multiple issues in the ``blendbsdf`` plugin: incorrect PDF in
    ``sample()``, missing ``eval_null_transmission`` method, and incorrect
    sampling weight in both ``blendbsdf`` and ``blendphase``.
    (PR `#1681
    <https://github.com/mitsuba-renderer/mitsuba3/pull/1681>`__,
    contributed by `Baptiste Nicolet <https://github.com/bathal1>`__).
  - Fixed Embree memory leak in scalar modes where acceleration data
    structures were not properly cleaned up.
    (PR `#1767
    <https://github.com/mitsuba-renderer/mitsuba3/pull/1767>`__,
    contributed by `Delio Vicini <https://github.com/dvicini>`__).
  - Fixed ``ray_intersect_triangle`` in Python returning ``None`` instead of
    the result from the C++ call.
    (PR `#1780
    <https://github.com/mitsuba-renderer/mitsuba3/pull/1780>`__,
    contributed by `Jérémy Riviere <https://github.com/Poupine>`__).
  - Fixed numerical issues in AD (PRB) integrators.
    (PR `#1818
    <https://github.com/mitsuba-renderer/mitsuba3/pull/1818>`__,
    contributed by `Christian Döring <https://github.com/DoeringChristian>`__).
  - Fixed ``bitmap`` textures evaluating to 0 in CUDA double-precision
    variants, and similarly for ``sdfgrid``.
    (commits `e18c16 <https://github.com/mitsuba-renderer/mitsuba3/commit/e18c16573f0948b1bc00a2fed2216bff8f9f6ad6>`__,
    `54cc70 <https://github.com/mitsuba-renderer/mitsuba3/commit/54cc70eb79180bc10d55d90725c6509b22735949>`__).
  - Fixed ``hide_emitters`` to handle custom shapes.
    (commit `3f968c <https://github.com/mitsuba-renderer/mitsuba3/commit/3f968c544efae3560bf22ff08aef62d746c14561>`__).
  - Restored ``resources`` feature in ``load_dict()``. (PR `#1829
    <https://github.com/mitsuba-renderer/mitsuba3/pull/1829>`__).
  - Fixed mesh not respecting explicitly provided normals (normals would be
    recomputed unconditionally). (PR `#1762
    <https://github.com/mitsuba-renderer/mitsuba3/pull/1762>`__,
    contributed by `Delio Vicini <https://github.com/dvicini>`__).
  - Added missing ``si.compute_uv_partials(ray)`` for AOV type ``duv_dy``.
    (PR `#1772
    <https://github.com/mitsuba-renderer/mitsuba3/pull/1772>`__,
    contributed by `Sebastian Winberg <https://github.com/winbergs>`__).
  - Fixed handling of 3x3 transforms in ``Properties``.
    (PR `#1764
    <https://github.com/mitsuba-renderer/mitsuba3/pull/1764>`__).
  - Handle differentiation through ``aov`` when no AOVs carry gradients.
    (commit `f235aa <https://github.com/mitsuba-renderer/mitsuba3/commit/f235aa229ed97160aae44e834553eb4793dfe111>`__).
  - Fixed ``KDTree`` builds on MSVC.
    (commit `9e542b <https://github.com/mitsuba-renderer/mitsuba3/commit/9e542b6896be5fca24bd45586558b324f32a6fd8>`__).
  - Fixed ``shapegroup.h`` compilation when no vectorized backend is available.
    (commit `85ae57 <https://github.com/mitsuba-renderer/mitsuba3/commit/85ae571244d812e3d83f17cfecbe82fb3b51a1dd>`__).
  - Handle numpy scalars in ``Properties``.
    (PR `#1788
    <https://github.com/mitsuba-renderer/mitsuba3/pull/1788>`__).
  - Fixed ``__repr__`` for Python-created meshes.
    (PR `#1753
    <https://github.com/mitsuba-renderer/mitsuba3/pull/1753>`__,
    contributed by `Delio Vicini <https://github.com/dvicini>`__).
  - Fixed build compatibility with newer CMake versions.
    (commit `eb65b9 <https://github.com/mitsuba-renderer/mitsuba3/commit/eb65b90dea1abbb05bb3101237751819236717fd>`__).


Mitsuba 3.7.1
-------------
*September 17, 2025*

- Upgrade Dr.Jit to version `1.2.0
  <https://github.com/mitsuba-renderer/drjit/releases/tag/v1.2.0>`__. This
  release brings several important improvements and several bug fixes:

  - **Event API** for fine-grained GPU kernel timing and synchronization,
    enabling better performance profiling.
  - **Enhanced CUDA-OpenGL interoperability** with simplified APIs for
    efficient data sharing between CUDA and OpenGL.
  - **Register spilling to shared memory** on CUDA backend, improving
    performance for complex kernels with high register pressure.
  - **Memory view support** for zero-copy data access from Python.

  The remainder lists Mitsuba-specific additions.

- **Improvements**:

  - Improved bump and normal mapping with two important fixes for more robust
    and artifact-free rendering. Both the ``bumpmap`` and ``normalmap`` BSDFs now
    include: (1) **Invalid normal flipping** - ensures perturbed normals are always
    consistent with the geometric normal by flipping shading normals when needed,
    following the approach in Schüssler et al. 2017 :cite:`Schuessler2017Microfacet`.
    (2) **Microfacet-based shadowing** - smooths shadow terminator artifacts using
    the shadowing function from Estevez et al. 2019 :cite:`Estevez2019`. Both
    features are enabled by default but can be disabled via the
    ``flip_invalid_normals`` and ``use_shadowing_function`` parameters for
    backwards compatibility. (commit `e32d71 <https://github.com/mitsuba-renderer/mitsuba3/commit/e32d71807c2c434c55ad9f898601b7df7bc773be>`__,
    contributed by `Delio Vicini <https://github.com/dvicini>`__).
  - Improved sunsky documentation. (PR `#1743
    <https://github.com/mitsuba-renderer/mitsuba3/pull/1743>`__,
    contributed by `Mattéo Santini <https://github.com/matttsss>`__).
  - Added support for vcalls of Texture. (commit `6b1603 <https://github.com/mitsuba-renderer/mitsuba3/commit/6b1603c77204aa1655255386d51c91d0d94e953d>`__).
  - Added Python bindings for ``field<T>`` types. (PR `#1736
    <https://github.com/mitsuba-renderer/mitsuba3/pull/1736>`__,
    contributed by `Delio Vicini <https://github.com/dvicini>`__).
  - Allow multiple Python objects to refer to the same ``Object*``. (PR `#1740
    <https://github.com/mitsuba-renderer/mitsuba3/pull/1740>`__).

- **Bug fixes**:

  - Fixed bug with unintentional reordering of channels when serializing and
    deserializing a Bitmap with more than 10 channels. (commit `e84b18 <https://github.com/mitsuba-renderer/mitsuba3/commit/e84b18f01079fddce7a24ca811006e35efee1b15>`__,
    contributed by `Sebastian Winberg <https://github.com/winbergs>`__).
  - Fixed ``hide_emitters`` behavior for ``area`` emitters in ``path``
    integrator and all other integrators. (commits `3c3bf1 <https://github.com/mitsuba-renderer/mitsuba3/commit/3c3bf14c1e58b3e5c6a033e3b724f33bd53d425d>`__,
    `075513 <https://github.com/mitsuba-renderer/mitsuba3/commit/0755134e09cbba86fd23faea9b4350bcff9fea9a>`__,
    `c967a0 <https://github.com/mitsuba-renderer/mitsuba3/commit/c967a0a2451173857dd701cf2051496345f04abc>`__).
  - Fixed KDTree reference counting and shutdown procedure. (commit `14c8c9 <https://github.com/mitsuba-renderer/mitsuba3/commit/14c8c9763ec246d9efd41681a2928fec74d057f1>`__).
  - Fixed compilation issues of the KDTree. (commit `65b381 <https://github.com/mitsuba-renderer/mitsuba3/commit/65b38126b34b2426677ea5a8d29b7462f813acbc>`__).
  - Prevent NaN values for normals of triangles with zero area. (PR `#1733
    <https://github.com/mitsuba-renderer/mitsuba3/pull/1733>`__,
    contributed by `Delio Vicini <https://github.com/dvicini>`__).
  - Prevent users updating the ``UniformSpectrum`` with a float of size
    different than 1. (PR `#1722 <https://github.com/mitsuba-renderer/mitsuba3/pull/1722>`__,
    contributed by `Mattéo Santini <https://github.com/matttsss>`__).
  - Added Image manipulation tutorial back in the "How-to Guides". (commit `465609 <https://github.com/mitsuba-renderer/mitsuba3/commit/4656091747b8a07ce8957a1944a81bde32e02048>`__,
    contributed by `Baptiste Nicolet <https://github.com/bathal1>`__).
  - Add support for JIT-freeting to the sunsky classes. (commit
    `f07f26 <https://github.com/mitsuba-renderer/mitsuba3/commit/f07f26c5eeee645113fdbd7d3e627cb4a2124ab2>`__).


Mitsuba 3.7.0
-------------
*August 7, 2025*

- Upgrade Dr.Jit to version `1.1.0
  <https://github.com/mitsuba-renderer/drjit/releases/tag/v1.1.0>`__. The
  following list summarizes major new features added to Dr.Jit. See the `Dr.Jit
  release notes <https://drjit.readthedocs.io/en/v1.1.0/changelog.html>`__ for
  additional detail and various smaller features that are not listed here.

  - **Cooperative vectors** and a **neural network library**: Dr.Jit now
    supports efficient `matrix-vector arithmetic
    <https://drjit.readthedocs.io/en/v1.1.0/coop_vec.html>`__ that compiles to
    tensor core machine instructions on NVIDIA GPUs and packet instructions
    (e.g., AVX512) on the LLVM backend. A modular `neural network library
    <https://drjit.readthedocs.io/en/v1.1.0/nn.html>`__ facilitates evaluating
    and optimizing fully fused MLPs in rendering code. (Dr.Jit PR `#384
    <https://github.com/mitsuba-renderer/drjit/pull/384>`__, Dr.Jit-Core PR
    `#141 <https://github.com/mitsuba-renderer/drjit-core/pull/141>`__).

  - **Hash grid encoding**: Neural network hash grid encoding inspired by
    Instant NGP, including both traditional hash grids and permutohedral
    encodings for high-dimensional inputs.
    (Dr.Jit PR `#390 <https://github.com/mitsuba-renderer/drjit/pull/390>`__,
    contributed by `Christian Döring <https://github.com/DoeringChristian>`__
    and `Merlin Nimier-David <https://merlin.nimierdavid.fr>`__).

  - **Function freezing**: The :py:func:`@drjit.freeze <drjit.freeze>`
    decorator eliminates repeated tracing overhead by `caching and replaying
    JIT-compiled kernels
    <https://drjit.readthedocs.io/en/v1.1.0/freeze.html>`__, which can dramatically
    accelerate programs with repeated computations.
    (Dr.Jit PR `#336 <https://github.com/mitsuba-renderer/drjit/pull/336>`__,
    Dr.Jit-Core PR `#107 <https://github.com/mitsuba-renderer/drjit-core/pull/107>`__,
    contributed by `Christian Döring <https://github.com/DoeringChristian>`__).

  - **Shader Execution Reordering (SER)**: :py:func:`drjit.reorder_threads`
    shuffles threads to reduce warp-level divergence, improving performance for
    branching code.
    (Dr.Jit PR `#395 <https://github.com/mitsuba-renderer/drjit/pull/395>`__,
    Dr.Jit-Core PR `#145 <https://github.com/mitsuba-renderer/drjit-core/pull/145>`__).

  - **New random number generation API**: The function :py:func:`drjit.rng`
    returns a :py:class:`drjit.random.Generator` object (resembling analogous
    API in NumPy, PyTorch, etc.) that computes high-quality random variates
    that are statistically independent within and across parallel streams.
    (Dr.Jit PR `#417 <https://github.com/mitsuba-renderer/drjit/pull/417>`__).

  - **Array resampling and convolution**: New functions
    :py:func:`drjit.resample` and :py:func:`drjit.convolve` support
    differentiable signal processing with various reconstruction filters.
    (Dr.Jit PRs `#358 <https://github.com/mitsuba-renderer/drjit/pull/358>`__,
    `#378 <https://github.com/mitsuba-renderer/drjit/pull/378>`__).

  - **Gradient-based optimizers**: New :py:mod:`drjit.opt` module with
    :py:class:`drjit.opt.SGD`, :py:class:`drjit.opt.Adam`, and
    :py:class:`drjit.opt.RMSProp` optimizers. They improve upon the previous
    Mitsuba versions and include support for adaptive mixed-precision training.
    (Dr.Jit PRs `#345 <https://github.com/mitsuba-renderer/drjit/pull/345>`__,
    `#402 <https://github.com/mitsuba-renderer/drjit/pull/402>`__).

  - **TensorFlow interoperability**: :py:func:`@drjit.wrap <drjit.wrap>`
    enables seamless integration with TensorFlow.
    (Dr.Jit PR `#301 <https://github.com/mitsuba-renderer/drjit/pull/301>`__,
    contributed by `Jakob Hoydis <https://github.com/jhoydis>`__).

  - **Enhanced tensor operations**: New functions :py:func:`drjit.concat`,
    :py:func:`drjit.take`, :py:func:`drjit.take_interp`, and
    :py:func:`drjit.moveaxis` for tensor manipulation.

  - **Performance improvements**: Packet scatter-add operations, optimized
    texture access, and faster :py:func:`drjit.rsqrt` on the LLVM backend
    (Dr.Jit PRs `#343 <https://github.com/mitsuba-renderer/drjit/pull/343>`__,
    `#329 <https://github.com/mitsuba-renderer/drjit/pull/329>`__, `#406
    <https://github.com/mitsuba-renderer/drjit/pull/406>`__, Dr.Jit-Core PR
    `#151 <https://github.com/mitsuba-renderer/drjit-core/pull/151>`__),

  The remainder lists Mitsuba-specific additions.

- **Function freezing**. Using the previously mentioned :py:func:`@dr.freeze
  <drjit.freeze>` feature, it is now possible to *freeze* functions that call
  :py:func:`mi.render() <mitsuba.render>`. Rendering another view (e.g., from a
  different viewpoint or with a different material parameter) then merely
  launches the previously compiled kernels instead of tracing the rendering
  process again. This unlocks significant acceleration when repeatedly
  rendering complex scenes from Python (e.g., in optimization loops or
  real-time applications). Some related changes in Mitsuba were required to
  make this possible. (PRs `#1477
  <https://github.com/mitsuba-renderer/mitsuba3/pull/1477>`__, `#1602
  <https://github.com/mitsuba-renderer/mitsuba3/pull/1602>`__, `#1642
  <https://github.com/mitsuba-renderer/mitsuba3/pull/1642>`__,
  contributed by `Christian Döring <https://github.com/DoeringChristian>`__).

- **AD integrators and moving geometry**. All automatic
  differentiation integrators have been updated to correctly handle continuous
  derivative terms arising from moving geometry. In particular, the
  *continuous* (i.e., non-boundary) derivative of various integrators was
  missing partial derivative terms that could be required in certain geometry
  optimization applications. The updated integrators also run ~30% faster
  thanks to Shader Execution Reordering (SER). (PR `#1680
  <https://github.com/mitsuba-renderer/mitsuba3/pull/1680>`__). We thank
  `Markus Worchel <https://github.com/mworchel>`__, Ugo Pavo Finnendahl, and
  `Marc Alexa <https://www.cg.tu-berlin.de/people/marc-alexa>`__ for bringing
  this issue to our attention.

- **Gaussian splatting**. Two new shape plugins support volumetric rendering
  applications based on 3D Gaussian splatting: :ref:`ellipsoids
  <shape-ellipsoids>` is an anisotropic ellipsoid primitives using closed-form
  ray intersection, while :ref:`ellipsoidsmesh <shape-ellipsoidsmesh>` uses a
  mesh-based representation. The :ref:`volprim_rf_basic integrator
  documentation <integrator-volprim_rf_basic>` integrator renders emissive
  volumes based on them (PR `#1464
  <https://github.com/mitsuba-renderer/mitsuba3/pull/1464>`__, contributed by
  `Sebastien Speierer <https://github.com/Speierers>`__).

- The new :ref:`sunsky <emitter-sunsky>` plugin implements
  Hosek-Wilkie models for the `sun
  <https://ieeexplore.ieee.org/document/6459496>`__ and `sky
  <https://dl.acm.org/doi/10.1145/2185520.2185591>`__, where sampling of the
  latter is based on Nick Vitsas and Konstantinos Vardis' `Truncated Gaussian
  Mixture Model
  <https://diglib.eg.org/items/b3f1efca-1d13-44d0-ad60-741c4abe3d21>`__. (PR
  `#1473 <https://github.com/mitsuba-renderer/mitsuba3/pull/1473>`__, `#1461
  <https://github.com/mitsuba-renderer/mitsuba3/pull/1461>`__, `#1491
  <https://github.com/mitsuba-renderer/mitsuba3/pull/1491>`__, contributed by
  `Mattéo Santini <https://github.com/matttsss>`__).

- **Shader Execution Reordering (SER)**. The
  :py:func:`Scene.ray_intersect() <mitsuba.Scene.ray_intersect>` and
  :py:func:`Scene.ray_intersect_preliminary()
  <mitsuba.Scene.ray_intersect_preliminary>` methods now accept a ``reorder``
  parameter to trigger thread reordering on CUDA backends, which shuffles
  threads into coherent warps based on shape IDs. Performance improvements vary
  by scene complexity (ranging from 0.67x to 1.95x speedup). SER can be
  controlled globally via the scene's ``allow_thread_reordering`` parameter or
  by disabling :py:attr:`drjit.JitFlag.ShaderExecutionReordering`. Most
  integrators have been updated to use SER by default. (PR `#1623
  <https://github.com/mitsuba-renderer/mitsuba3/pull/1623>`__).

- The performance of ray tracing kernels run through the CUDA/OptiX backend
  was significantly improved. Previously, several design decisions kept Mitsuba
  off the OptiX "fast path", which is now fixed. (PRs `#1561
  <https://github.com/mitsuba-renderer/mitsuba3/pull/1561>`__, `#1563
  <https://github.com/mitsuba-renderer/mitsuba3/pull/1563>`__, `#1568
  <https://github.com/mitsuba-renderer/mitsuba3/pull/1568>`__).

- Mitsuba now targets the OptiX 8.0 ABI available on NVIDIA driver version 535
  or newer. (PR `#1480
  <https://github.com/mitsuba-renderer/mitsuba3/pull/1480>`__).

- Bitmap textures now use half precision by default. (PR `#1478
  <https://github.com/mitsuba-renderer/mitsuba3/pull/1478>`__.)

- Improvements to the :py:class:`mitsuba.Shape` interface. (PRs `#1484
  <https://github.com/mitsuba-renderer/mitsuba3/pull/1484>`__, `#1485
  <https://github.com/mitsuba-renderer/mitsuba3/pull/1485>`__).

- The Mitsuba optimizers (e.g. Adam) were removed. They are now aliases to more
  sophisticated implementations in Dr.Jit. (Mitsuba PR `#1569
  <https://github.com/mitsuba-renderer/mitsuba3/pull/1569>`__, Dr.Jit PR `#345
  <https://github.com/mitsuba-renderer/drjit/pull/345>`).

- The ``Transform`` API became more relaxed---for example,
  :py:func:`Transform4f.scale() <mituba.Transform4f.scale>` and
  :py:func:`Transform4f().scale() <mituba.Transform4f.scale>` are now both
  equivalent ways of creating a transformation. This removes an API break
  introduced in Mitsuba version 3.6.0. (PR `#1638
  <https://github.com/mitsuba-renderer/mitsuba3/pull/1638>`__).

- **Refactoring**. The codebase underwent several major refactoring passes to
  remove technical debt:

  1. Removal of the legacy thread system and replacement with standard C++
     constructs (PR `#1622 <https://github.com/mitsuba-renderer/mitsuba3/pull/1622>`__).

  2. Removal of the legacy object system and replacement with standard C++
     constructs; rewrite of the :py:class:`mi.Properties <mitsuba.Properties>`
     and plugin loader implementations (PR `#1630
     <https://github.com/mitsuba-renderer/mitsuba3/pull/1630>`__).

  3. Switched to a new parser and scene IR common to both XML and dictionary
     parsing; further work on :py:class:`mi.Properties <mitsuba.Properties>`
     (PRs `#1669 <https://github.com/mitsuba-renderer/mitsuba3/pull/1669>`__,
     `#1676 <https://github.com/mitsuba-renderer/mitsuba3/pull/1676>`__)

  4. Replaced `Transform4f` by specialized affine and perspective
     transformations. (PR `#1679 <https://github.com/mitsuba-renderer/mitsuba3/pull/1679>`__).

  5. Pass over the test suite to accelerate CI test runs (PR `#1659
     <https://github.com/mitsuba-renderer/mitsuba3/pull/1659>`__)

  This is part of an ongoing effort to modernize and improve legacy Mitsuba code.

- Added an API to easily read/write tensor files from Python and access them
  as Dr.Jit tensor instances in Python/C++ code (PR `#1705
  <https://github.com/mitsuba-renderer/mitsuba3/pull/1705>`__).

- The :ref:`rawconstant <spectrum-rawconstant>` texture plugin stores raw 1D/3D values without
  any color space conversion or spectral upsampling, useful when exact numerical values need to
  be preserved.  (PR `#1496 <https://github.com/mitsuba-renderer/mitsuba3/pull/1496>`__,
  contributed by `Merlin Nimier-David <https://merlin.nimierdavid.fr>`__).

- Various minor improvements and fixes.
  (PRs `#1350 <https://github.com/mitsuba-renderer/mitsuba3/pull/1350>`__,
  `#1495 <https://github.com/mitsuba-renderer/mitsuba3/pull/1495>`__,
  `#1496 <https://github.com/mitsuba-renderer/mitsuba3/pull/1496>`__,
  `#1527 <https://github.com/mitsuba-renderer/mitsuba3/pull/1527>`__,
  `#1540 <https://github.com/mitsuba-renderer/mitsuba3/pull/1540>`__,
  `#1545 <https://github.com/mitsuba-renderer/mitsuba3/pull/1545>`__,
  `#1547 <https://github.com/mitsuba-renderer/mitsuba3/pull/1547>`__,
  `#1528 <https://github.com/mitsuba-renderer/mitsuba3/pull/1528>`__,
  `#1583 <https://github.com/mitsuba-renderer/mitsuba3/pull/1583>`__,
  `#1522 <https://github.com/mitsuba-renderer/mitsuba3/pull/1522>`__,
  `#1600 <https://github.com/mitsuba-renderer/mitsuba3/pull/1600>`__,
  `#1627 <https://github.com/mitsuba-renderer/mitsuba3/pull/1627>`__,
  `#1628 <https://github.com/mitsuba-renderer/mitsuba3/pull/1628>`__,
  `#1656 <https://github.com/mitsuba-renderer/mitsuba3/pull/1656>`__,
  `#1663 <https://github.com/mitsuba-renderer/mitsuba3/pull/1663>`__,
  `#1668 <https://github.com/mitsuba-renderer/mitsuba3/pull/1668>`__,
  `#1678 <https://github.com/mitsuba-renderer/mitsuba3/pull/1678>`__,
  `#1696 <https://github.com/mitsuba-renderer/mitsuba3/pull/1696>`__, and
  `#1702 <https://github.com/mitsuba-renderer/mitsuba3/pull/1702>`__).

Mitsuba 3.6.4
-------------
*February 4, 2025*

- Upgrade Dr.Jit to version `1.0.5 <https://github.com/mitsuba-renderer/drjit/releases/tag/v1.0.5>`__.
- Fix normalmap `1a4bea <https://github.com/mitsuba-renderer/mitsuba3/commit/1a4bea212c129a5d0239e533107473a5ca89230a>`__
- Fallback mechanism for numerical issues in silhouette sampling `ce4af8 <https://github.com/mitsuba-renderer/mitsuba3/commit/ce4af8d31b464f1fc5f52688365eb598272e0153>`__

Mitsuba 3.6.3
-------------
*January 29, 2025*

- Release was retracted

Mitsuba 3.6.2
-------------
*January 16, 2025*

- Enable parallel scene loading by default in ``mitsuba`` CLI (regression)
  `338898 <https://github.com/mitsuba-renderer/mitsuba3/commit/338898dcf7b26d70523f22a58d4ac474a6cf8e5c>`__
- Improved ``bitmap`` construction in scalar variants
  `6af4d3 <https://github.com/mitsuba-renderer/mitsuba3/commit/6af4d377c52bc13b7cafa24cd17b96d68b898f87>`__

Mitsuba 3.6.1
-------------
*January 16, 2025*

- Improve robustness of parallel scene loading
  `8d48f5 <https://github.com/mitsuba-renderer/mitsuba3/commit/8d48f585f07c6559d9aa346507b5e0c007c02513>`__
- Fixes to ``mi.sample_tea_float``
  `fd16fb <https://github.com/mitsuba-renderer/mitsuba3/commit/fd16fbe2e711379bfb36c3d8bcd5bb066ad0ae82>`__
- Support for complex numbers or quaternions in ``mi.ad.Adam`` optimizer
  `eff5bf <https://github.com/mitsuba-renderer/mitsuba3/commit/eff5bf6eae8cc5448af0193f7be0d0cdbf9c41d2>`__
- Improved error message when ``mi.load_dict`` fails
  `7db540 <https://github.com/mitsuba-renderer/mitsuba3/commit/7db5401dcdbdcee70fd28b0736313f1365f279f8>`__
- Add missing implementations for `spot` emitter (for AD)
  `11b56f <https://github.com/mitsuba-renderer/mitsuba3/commit/11b56fc107fc9613bad493aee28dfb70fd4bf8c6>`__

Mitsuba 3.6.0
-------------
*November 25, 2024*

This release comes with a major overhaul of some of the internal components of
Mitsuba 3. Namely, the Python bindings are now created using
`nanobind <https://github.com/wjakob/nanobind>`__ and the just-in-time compiler
Dr.Jit was updated to `version 1.0.0 <https://drjit.readthedocs.io/en/stable/changelog.html#drjit-1-0-0-november-21-2024>`__.

These upgrades lead to the following:

- Performance boost: 1.2x to 2x speedups depending on the JIT backend and scene size
- Improved stubs: auto-completion and type-checking has been greatly improved
- More variants on PyPI: thirteen variants are available in the pre-built wheels

Some breaking changes were made in this process. Please refer to the
`porting guide <https://mitsuba.readthedocs.io/en/v3.6.0/porting_3_6.html>`__ to
get a comprehensive overview of these changes.

This release also includes a series of bug fixes, quality of life improvements
and new features. Here's a non-exhaustive list:

- Support for Embree's robust intersection flag
  `96e0af <https://github.com/mitsuba-renderer/mitsuba3/commit/96e0af2de054c6d21e0ac2f68dd41bcd2cb469e5>`__
- Callback system for variant changes
  `#1367 <https://github.com/mitsuba-renderer/mitsuba3/pull/1367>`__
- ``MeshPtr`` for vectorized ``Mesh`` method calls
  `#1319 <https://github.com/mitsuba-renderer/mitsuba3/pull/1319>`__
- Aliases for the ``ArrayX`` types of Dr.Jit
  `2e86e5 <https://github.com/mitsuba-renderer/mitsuba3/commit/2e86e5e013b397391d6a59b09ee8238df03589b4>`__
- Fix attribute evaluation for ``twosided`` BSDFs
  `5508ee <https://github.com/mitsuba-renderer/mitsuba3/commit/5508ee6a392e2b32c1a4360742cbe9c966586458>`__ .. `7528d9 <https://github.com/mitsuba-renderer/mitsuba3/commit/7528d9fb2d9012e97ebade224685cc8620a647cd>`__
- A new `guide for using Mitsuba 3 in WSL 2 <https://mitsuba.readthedocs.io/en/v3.6.0/src/optix_setup.html>`__
- ``batch`` sensors expose their inner ``Sensor`` objects when traversed with ``mi.traverse()``
  `#1297 <https://github.com/mitsuba-renderer/mitsuba3/pull/1297>`__
- Python stubs improvements
  `#1260 <https://github.com/mitsuba-renderer/mitsuba3/pull/1260>`__ `#1238 <https://github.com/mitsuba-renderer/mitsuba3/pull/1238>`__
- Updated wheel build process with new variants
  `#1355 <https://github.com/mitsuba-renderer/mitsuba3/pull/1355>`__

Mitsuba 3.5.2
-------------
*June 5, 2024*

Most likely the last release which uses `pybind11 <https://pybind11.readthedocs.io>`__.

- OptiX scene clean-ups could segfault
  `03f5e1 <https://github.com/mitsuba-renderer/mitsuba3/commit/03f5e1362d0cf1cc8c4edbd6e0e7bfd5ee8705a0>`__

Mitsuba 3.5.1
-------------
*June 5, 2024*

- Upgrade Dr.Jit to `[v0.4.6] <https://github.com/mitsuba-renderer/drjit/releases/tag/v0.4.6>`__
- More robust scene clean-up when using Embree
  `7bb672 <https://github.com/mitsuba-renderer/mitsuba3/commit/7bb672c32d64ad9a4996d3c7700d445d2c5750bc>`__
- Support for AOV fields in Python AD integrators
  `f3b427 <https://github.com/mitsuba-renderer/mitsuba3/commit/f3b427e02ca9dd1fb2e0fb9b993c67a2779d2052>`__
- Fix potential segfault during OptiX scene clean-up
  `0bcfc7 <https://github.com/mitsuba-renderer/mitsuba3/commit/0bcfc72b846cd5483109b1323301755e23926e76>`__
- Improve and fix Mesh PMF computations
  `ced7b2 <https://github.com/mitsuba-renderer/mitsuba3/commit/ced7b2204d7d8beefa149a6c5b43e2ff5796a725>`__ .. `7d2951 <https://github.com/mitsuba-renderer/mitsuba3/commit/7d2951a5f3f55a0bda4f40e3c4299441f05e70d5>`__
- ``Shape.parameters_grad_enabled`` now only applies to parameters that introduce visibility discontinuities
  `3013ad <https://github.com/mitsuba-renderer/mitsuba3/commit/3013adb4f12a491f8dd37c32bcedf55c7998f9e8>`__
- The ``measuredpolarized`` plugin is now supported in vectorized variants
  `68b3a5 <https://github.com/mitsuba-renderer/mitsuba3/commit/68b3a5f20ea00eb83631a7c48585162c6d901a7d>`__
- Fix an issue where the ``constant`` plugin would not reuse kernels
  `deebe4 <https://github.com/mitsuba-renderer/mitsuba3/commit/deebe4c64586c129bb0b0280bbaf376e2315991c>`__
- Minor changes to support Nvidia v555 drivers
  `19bf5a <https://github.com/mitsuba-renderer/mitsuba3/commit/19bf5a4d82e760614f766067baf0c8add3bc8a41>`__
- Many numerical and performance improvements to the ``sdfgrid`` shape
  `455de4 <https://github.com/mitsuba-renderer/mitsuba3/commit/455de408abf7660e1667a1ed810fc6fd903b9db3>`__ .. `9e156b <https://github.com/mitsuba-renderer/mitsuba3/commit/9e156bdf3a33042b16593e3f5de40acb7d22da64>`__

Mitsuba 3.5.0
-------------

- New projective sampling based integrators, see PR `#997 <https://github.com/mitsuba-renderer/mitsuba3/pull/997>`__ for more details.
  Here's a brief overview of some of the major or breaking changes:

  - New ``prb_projective`` and ``direct_projective`` integrators
  - New curve/shadow optimization tutorial
  - Removed reparameterizations
  - Can no longer differentiate ``instance``, ``sdfgrid`` and ``Sensor``'s positions

Mitsuba 3.4.1
-------------
*December 11, 2023*

- Upgrade Dr.Jit to `[v0.4.4] <https://github.com/mitsuba-renderer/drjit/releases/tag/v0.4.4>`__

  - Solved threading/concurrency issues which could break loading of large scenes or long running optimizations
- Scene's bounding box now gets updated on parameter changes
  `97d4b6 <https://github.com/mitsuba-renderer/mitsuba3/commit/97d4b6ad4c1ba3471642c177cee01d3adf0bf22e>`__
- Python bindings for ``mi.lookup_ior``
  `d598d7 <https://github.com/mitsuba-renderer/mitsuba3/commit/d598d79a7d21c76ac9b422b3488137b1d28a33f9>`__
- Fixes to ``mask`` BSDF when differentiated
  `ee87f1 <https://github.com/mitsuba-renderer/mitsuba3/commit/ee87f1c01aa1b731bc58057ed9e6944046460a69>`__
- Ray sampling is fixed when ``sample_border`` is used
  `c10b87 <https://github.com/mitsuba-renderer/mitsuba3/commit/c10b87b072634db15d55a7dbc55cc3cf8f7c844c>`__
- Rename OpenEXR shared library
  `9cc3bf <https://github.com/mitsuba-renderer/mitsuba3/commit/9cc3bf495da10dcd28e80cc14a145fb178a5ef4c>`__
- Handle phase function differentiation in ``prbvolpath``
  `5f9eeb <https://github.com/mitsuba-renderer/mitsuba3/commit/5f9eebd41a3a939096d4509b1d2504586a3bf7c6>`__
- Fixes to linear ``retarder``
  `8033a8 <https://github.com/mitsuba-renderer/mitsuba3/commit/8033a807091f8315c5cef25f4f1a36a3766fb223>`__
- Avoid copies to host when building 1D distributions
  `825f44 <https://github.com/mitsuba-renderer/mitsuba3/commit/825f44f081fb43b23589b2bf0b9b7071af858f2a>`__ .. `8f71fe <https://github.com/mitsuba-renderer/mitsuba3/commit/8f71fe995f40923449478ee05500918710ef27f6>`__
- Fixes to linear ``retarder``
  `8033a8 <https://github.com/mitsuba-renderer/mitsuba3/commit/8033a807091f8315c5cef25f4f1a36a3766fb223>`__
- Sensor's prinicpal point is now exposed throught ``m̀i.traverse()``
  `f59faa <https://github.com/mitsuba-renderer/mitsuba3/commit/f59faa51929b506608a66522dc841f5317a8d43c>`__
- Minor fixes to ``ptracer`` which could result in illegal memory accesses
  `3d902a <https://github.com/mitsuba-renderer/mitsuba3/commit/3d902a4dbf176c8c8d08e5493f23623659295197>`__
- Other various minor bug fixes

Mitsuba 3.4.0
-------------
*August 29, 2023*

- Upgrade Dr.Jit to v0.4.3
- Add ``mi.variant_context()``: a Python context manager for setting variants
  `96b219 <https://github.com/mitsuba-renderer/mitsuba3/commit/96b219d75a69f997623c76611fb6d0b90e2c5c3e>`__
- Emitters may now define a sampling weight
  `9a5f4c <https://github.com/mitsuba-renderer/mitsuba3/commit/9a5f4c0d5f52de7553beb64e82ad139fce879649>`__
- Fix ``bsplinecurve`` and ``linearcurve`` shading frames
  `3875f9 <https://github.com/mitsuba-renderer/mitsuba3/commit/3875f9adda5eddf9b233901d52dac6b9238a5c83>`__
- Add implementation of ``LargeSteps`` method for mesh optimizations (includes a new tutorial)
  `48e642 <https://github.com/mitsuba-renderer/mitsuba3/commit/48e64283814297bd89306cd4beba718221eacaf3>`__ .. `130ed5 <https://github.com/mitsuba-renderer/mitsuba3/commit/130ed5522887f5405736f28f2081d04b1c1852c3>`__
- Support for spectral phase functions
  `c7d5c7 <https://github.com/mitsuba-renderer/mitsuba3/commit/c7d5c75707046ee9ade56604f8a0b1c5b724b729>`__
- Additional resource folders can now be specified in ``mi.load_dict()``
  `66ea52 <https://github.com/mitsuba-renderer/mitsuba3/commit/66ea5285b1bc9a251eafa0b8449bb0d641e3fa1c>`__
- BSDFs can expose their attributes through a generic ``eval_attribute`` method
  `cfc425 <https://github.com/mitsuba-renderer/mitsuba3/commit/cfc425a2b5753127aeb818dab0ebab828dc8f060>`__ .. `c345d7 <https://github.com/mitsuba-renderer/mitsuba3/commit/c345d700bb273832d4ce2fd753929374fd076d64>`__
- New ``sdfgrid`` shape: a signed distance field on a regular grid
  `272a5b <https://github.com/mitsuba-renderer/mitsuba3/commit/272a5bf10e3590d9ae35144d0819396181bdaef2>`__ .. `618da8 <https://github.com/mitsuba-renderer/mitsuba3/commit/618da871d19cb36a3879230d3799f3341a657c08>`__
- Support for adjoint differentiation methods through the ``aov`` integrator
  `c9df8d <https://github.com/mitsuba-renderer/mitsuba3/commit/c9df8de011e2d835402a4fcc8fe6ef832b4ce40a>`__ .. `bff5cf <https://github.com/mitsuba-renderer/mitsuba3/commit/bff5cf240ad1676eea398c99e32f4d49f0f44925>`__
- Various fixes to ``prbvolpath``
  `6d78f2 <https://github.com/mitsuba-renderer/mitsuba3/commit/6d78f2ed30e746a718567a85a740db365e44407b>`__, `a94669 <https://github.com/mitsuba-renderer/mitsuba3/commit/a946691a0d5272a80ea45f7b5f22f31d697cf290>`__ , `91b0b7 <https://github.com/mitsuba-renderer/mitsuba3/commit/91b0b7e7c2732a131fac9149bf1db81429e946b0>`__
- Curve shapes (``bsplinecurve`` and ``linearcurve``) always have back-face culling enabled
  `188b25 <https://github.com/mitsuba-renderer/mitsuba3/commit/188b25425306fd373e69f07f183f0348d8952496>`__ .. `01ea7b <https://github.com/mitsuba-renderer/mitsuba3/commit/01ea7baedf433dc8c337b29b2741992a3a857ee8>`__
- ``Properties`` can now accept tensor objects, currenlty used in ``bitmap``, ``sdfgrid`` and ``gridvolume``
  `d030a3 <https://github.com/mitsuba-renderer/mitsuba3/commit/d030a3a13b0d222e3c6647ebc6ceb0919a2f296b>`__
- New ``hair`` BSDF shading model
  `91fc8e <https://github.com/mitsuba-renderer/mitsuba3/commit/91fc8e6356c95b665853a1d294da5187ea16bd39>`__ .. `0b9b04 <https://github.com/mitsuba-renderer/mitsuba3/commit/0b9b04aa2c6ca7d0e1b5f8503317b46f2bb972f8>`__
- Improvements to the ``batch`` sensor (performance, documentation, bug fixes)
  `527ed2 <https://github.com/mitsuba-renderer/mitsuba3/commit/527ed22c801666efd746aebcfed8c299748777f0>`__ .. `65e044 <https://github.com/mitsuba-renderer/mitsuba3/commit/65e0444c59c4d50dd8b8547b05b8a3707353df4a>`__
- Many missing Python bindings were added
- Other various minor bug fixes

Mitsuba 3.3.0
-------------
*April 25, 2023*

- Upgrade Dr.Jit to v0.4.2
- Emitters' members are opaque (fixes long JIT compilation times)
  `df940c <https://github.com/mitsuba-renderer/mitsuba3/commit/df940c128116ffa9518058573aa93dedaca6cc33>`__
- Sensors members are opaque (fixes long JIT compilation times)
  `c864e0 <https://github.com/mitsuba-renderer/mitsuba3/commit/c864e08f5bfa56388444e8ce0bb2751e35ee33d9>`__
- Fix ``cylinder``'s normals
  `d9ea8e <https://github.com/mitsuba-renderer/mitsuba3/commit/d9ea8e847a0ceea88ad3e28e1e41e36ce800d5b6>`__
- Fix next event estimation (NEE) in volume integrators
- ``mi.xml.dict_to_xml`` now supports volumes
  `15d63d <https://github.com/mitsuba-renderer/mitsuba3/commit/15d63df4d3eab283de0c7ed511c312bba504ec46>`__
- Allow extending ``AdjointIntegrator`` in Python
  `15d63d <https://github.com/mitsuba-renderer/mitsuba3/commit/15d63df4d3eab283de0c7ed511c312bba504ec46>`__
- ``mi.load_dict()`` is parallel (by default)
  `bb672e <https://github.com/mitsuba-renderer/mitsuba3/commit/bb672ed7cee006ff37819030b9f269f0da263568>`__
- Upsampling routines now support ``box`` filters
  `64e2ab <https://github.com/mitsuba-renderer/mitsuba3/commit/64e2ab1718e6f6959233b1f0ae18337e7a642684>`__
- The ``Mesh.write_ply()`` function writes ``s, t`` rather than ``u, v`` fields
  `fe4e44 <https://github.com/mitsuba-renderer/mitsuba3/commit/fe4e4484becc3a7997413f648b4efeb75667554b>`__
- All shapes can hold ``Texture`` attributes which can be evaluated
  `f6ec94 <https://github.com/mitsuba-renderer/mitsuba3/commit/f6ec944c4beb8b0136dff6136e52bc0851acd931>`__
- Radiative backpropagation style integrators use less memory
  `c1a9b8 <https://github.com/mitsuba-renderer/mitsuba3/commit/c1a9b8fa52cea4fff4e25a8169ad8be811b1574e>`__
- New ``bsplinecurve`` and ``linearcurve`` shapes
  `e4c847 <https://github.com/mitsuba-renderer/mitsuba3/commit/e4c847fedf9005f80bda58a9f6bcfd05581b884c>`__ .. `79eb02 <https://github.com/mitsuba-renderer/mitsuba3/commit/79eb026d6d594076994dba2c44de81c63b7806f4>`__

Mitsuba 3.2.1
-------------
*February 22, 2023*

- Upgrade Dr.Jit to v0.4.1
- ``Film`` plugins can now have error-compensated accumulation in JIT modes
  `afeefe <https://github.com/mitsuba-renderer/mitsuba3/commit/afeefedc8db0d7381e023f80c00f527ce28725b7>`__
- Fix and add missing Python bindings for ``Endpoint``/``Emitter``/``Sensor``
  `8f03c7 <https://github.com/mitsuba-renderer/mitsuba3/commit/8f03c7db7b697a2bac17fe960a8d4a6863bece4d>`__
- Numerically robust sphere-ray intersections
  `7d46e1 <https://github.com/mitsuba-renderer/mitsuba3/commit/7d46e10154b19945b2e4ee97ba7876ac917692c8>`__ .. `0b483b <https://github.com/mitsuba-renderer/mitsuba3/commit/0b483bff5fdcc6d9663d73626bb1dd46674311a6>`__
- Fix parallel scene loading with Python plugins
  `93bb99 <https://github.com/mitsuba-renderer/mitsuba3/commit/93bb99b1ed20a3263b2fd82f1d5ab3a333afc002>`__
- Various minor bug fixes

Mitsuba 3.2.0
-------------
*January 6, 2023*

- Upgrade Dr.Jit to v0.4.0

  - Various bug fixes
  - Stability improvements (race conditions, invalid code generation)
  - Removed 4 billion variable limit
- Add missing Python bindings for ``Shape`` and ``ShapePtr``
  `bdce95 <https://github.com/mitsuba-renderer/mitsuba3/commit/bdce9509f0504163678e81c6afdd7a8bc9c45340>`__
- Fix Python bindings for ``Scene``
  `4cd558 <https://github.com/mitsuba-renderer/mitsuba3/commit/4cd558587d711fb35444d5e21c2ab32f74776e65>`__
- Fix bug which would break the AD graph in ``spectral`` variants
  `f3ac81 <https://github.com/mitsuba-renderer/mitsuba3/commit/f3ac81bc5c6ce65d5843dde3a1d5f230353453e3>`__
- Parallel scene loading in JIT variants
  `48c14a <https://github.com/mitsuba-renderer/mitsuba3/commit/48c14a709dcc6da9e44583e85eda5735f1888093>`__ .. `187da9 <https://github.com/mitsuba-renderer/mitsuba3/commit/187da96afd45e14c17d82909fbbf50cb713c8196>`__
- Fix sampling of ``hg`` ``PhaseFunction``
  `10d351 <https://github.com/mitsuba-renderer/mitsuba3/commit/10d3514a0295cad4ac6d440c7ff326561c6da6a2>`__
- Fix `envmap` updating in JIT variants
  `7bf132 <https://github.com/mitsuba-renderer/mitsuba3/commit/7bf132f6ae3ec46085a7b24bdb1fcce84983425e>`__
- Expose ``PhaseFunction`` of ``Medium`` objects through ``mi.traverse()``
  `cca579 <https://github.com/mitsuba-renderer/mitsuba3/commit/cca5791aac22cdf7b3b12cd7a69f7a6800fc715b>`__

Mitsuba 3.1.1
-------------
*November 25, 2022*

- Fixed maximum limits for OptiX kernel launches
  `a8e698 <https://github.com/mitsuba-renderer/mitsuba3/commit/a8e69898eacde51954bbc91b34924448b4f8c954>`__


Mitsuba 3.1.0
-------------

New features
^^^^^^^^^^^^

- Enable ray tracing against two different scenes in a single kernel
  `df79cb <https://github.com/mitsuba-renderer/mitsuba3/commit/df79cb3e2837e9296bc3e4ff2afb57416af102f4>`__
- Make ``ShapeGroup`` traversable and updatable
  `e0871a <https://github.com/mitsuba-renderer/mitsuba3/commit/e0871aa8ab58b64216247ed189a77e5e009297d2>`__
- Enable differentiation of ``to_world`` in ``instance``
  `54d2d3 <https://github.com/mitsuba-renderer/mitsuba3/commit/54d2d3ab785f8fee4ade8581649ed82d653847cb>`__
- Enable differentiation of ``to_world`` in ``sphere``, ``rectangle``, ``disk`` and ``cylinder``
  `b5d8c5 <https://github.com/mitsuba-renderer/mitsuba3/commit/b5d8c5dc8f33b65613ca27819771950ab9909824>`__ .. `b5d8c5 <https://github.com/mitsuba-renderer/mitsuba3/commit/b5d8c5dc8f33b65613ca27819771950ab9909824>`__
- Enable differentiation of ``to_world`` in ``perspective`` and ``thinlens``
  `ea513f <https://github.com/mitsuba-renderer/mitsuba3/commit/ea513f73b65b8776afb75fdc8d40db4b1140345e>`__ .. `ea513f <https://github.com/mitsuba-renderer/mitsuba3/commit/ea513f73b65b8776afb75fdc8d40db4b1140345e>`__
- Add ``BSDF::eval_diffuse_reflectance()`` to most BSDF plugins
  `59af88 <https://github.com/mitsuba-renderer/mitsuba3/commit/59af884e6fae3a50074921136329d80462b32413>`__
- Add ``mi.OptixDenoiser`` class for simple denoising in Python
  `552931 <https://github.com/mitsuba-renderer/mitsuba3/commit/552931890df648a5416b0d54d15488f6e766797a>`__ .. `552931 <https://github.com/mitsuba-renderer/mitsuba3/commit/552931890df648a5416b0d54d15488f6e766797a>`__
- ``envmap`` plugin can be constructed from ``mi.Bitmap`` object
  `9389c8 <https://github.com/mitsuba-renderer/mitsuba3/commit/9389c8d1d16aa7a46d0a54f64eec1d10a1ae1ffd>`__

Other improvements
^^^^^^^^^^^^^^^^^^

- Major performance improvements in ``cuda_*`` variants with new version of Dr.Jit
- Deprecated ``samples_per_pass`` parameter
  `8ba852 <https://github.com/mitsuba-renderer/mitsuba3/commit/8ba8528abbad6add1f6a97b30b79ce53c4ff37bf>`__
- Fix rendering progress bar on Windows
  `d8db80 <https://github.com/mitsuba-renderer/mitsuba3/commit/d8db806ae286358b31ade67dc714de666b25443f>`__
- ``obj`` file parsing performance improvements on Windows
  `28660f <https://github.com/mitsuba-renderer/mitsuba3/commit/28660f3ab9db8f1da58cc38d2fd309cff4871e7e>`__
- Fix ``mi.luminance()`` for monochromatic modes
  `61b951 <https://github.com/mitsuba-renderer/mitsuba3/commit/61b9516a742f29e3a5d20e41c50be90d04509539>`__
- Add bindings for ``PluginManager.create_object()``
  `4ebf70 <https://github.com/mitsuba-renderer/mitsuba3/commit/4ebf700c61e92bb494d605527961882da47a71c0>`__
- Fix ``SceneParameters.update()`` unnecessary hash computation
  `f57e74 <https://github.com/mitsuba-renderer/mitsuba3/commit/f57e7416ac263445e1b74eeaf661361f4ba94855>`__
- Fix numerical instabilities with ``box`` filter splatting
  `2d8976 <https://github.com/mitsuba-renderer/mitsuba3/commit/2d8976266588e9b782f63f689c68648424b4898d>`__
- Improve ``math::bisect`` algorithm
  `7ca09a <https://github.com/mitsuba-renderer/mitsuba3/commit/7ca09a3ad95cec306c538493fa8450a096560891>`__
- Fix syntax highlighting in documentation and tutorials
  `5aa271 <https://github.com/mitsuba-renderer/mitsuba3/commit/5aa271684424eca5a46f93946536bc7d0c1bc099>`__
- Fix ``Optimizer.set_learning_rate`` for ``int`` values
  `53143d <https://github.com/mitsuba-renderer/mitsuba3/commit/53143db05739b964b7a489f58dbd1bd4da87533c>`__
- Various minor improvements to the Python typing stub generation
  `b7ef34 <https://github.com/mitsuba-renderer/mitsuba3/commit/b7ef349e063b632c41c94243f5df4bdffe2a9ab4>`__ .. `ad72a5 <https://github.com/mitsuba-renderer/mitsuba3/commit/ad72a5361889bcef1f19b702a28956c1549d26e3>`__
- Minor improvements to the documentation
- Various other minor fixes

Mitsuba 3.0.2
-------------
*September 13, 2022*

- Change behavior of ``<spectrum ..>`` and ``<rgb ..>`` tag at scene loading for better consistency between ``*_rgb`` and ``*_spectral`` variants
  `f88383 <https://github.com/mitsuba-renderer/mitsuba3/commit/f883834a50e3dab694b4fe4ceafdfa1ae3712782>`__
- Polarization fixes
  `270988 <https://github.com/mitsuba-renderer/mitsuba3/commit/2709889b9b6970018d58cb0a974f99a885b31dbe>`__, `06c296 <https://github.com/mitsuba-renderer/mitsuba3/commit/06c2960b170a655cda831c57b674ec26da7a008f>`__
- Add PyTorch/Mitsuba interoperability tutorial using ``dr.wrap_ad()``
- Fix DLL loading crash when working with Mitsuba and PyTorch in Python
  `59d7b3 <https://github.com/mitsuba-renderer/mitsuba3/commit/59d7b35c0a7968957e8469f43c308683b63df5c4>`__
- Fix crash when evaluating Mitsuba ray tracing kernel from another thread in ``cuda`` mode.
  `cd0846 <https://github.com/mitsuba-renderer/mitsuba3/commit/cd0846ffc570b13ece9fb6c1d3a05411d1ce4eef>`__
- Add stubs for ``Float``, ``ScalarFloat`` and other builtin types
  `824917 <https://github.com/mitsuba-renderer/mitsuba3/commit/824917976176cb0a5b2a2b1cf1247e36e6b866ce>`__
- Plugins ``regular`` and ``blackbody`` have renamed parameters: ``wavelength_min``, ``wavelength_max`` (previously ``lambda_min``, ``lambda_max``)
  `9d3487 <https://github.com/mitsuba-renderer/mitsuba3/commit/9d3487c4846c5e9cc2a247afd30c4bbf3cbaae46>`__
- Dr.Jit Python stubs are generated during local builds
  `4302ca <https://github.com/mitsuba-renderer/mitsuba3/commit/4302caa8bfd200a0edd6455ba64f92eab2be5824>`__
- Minor improvements to the documentation
- Various other minor fixes

Mitsuba 3.0.1
-------------
*July 27, 2022*

- Various minor fixes in documentation
- Added experimental ``batch`` sensor plugin
  `098615 <https://github.com/mitsuba-renderer/mitsuba3/commit/09861525e6c2ab677172dffc6204768c3d424c3e>`__
- Fix LD sampler for JIT modes
  `98a8ec <https://github.com/mitsuba-renderer/mitsuba3/commit/98a8ecb2390ebf35ef5f54f28cccaf9ab267ea48>`__
- Prevent rebuilding of kernels for each sensor in an optimization
  `152352 <https://github.com/mitsuba-renderer/mitsuba3/commit/152352f87b5baea985511b2a80d9f91c3c945a90>`__
- Fix direction convention in ``tabphase`` plugin
  `49e40b <https://github.com/mitsuba-renderer/mitsuba3/commit/49e40bad03da536136d3c8563eca6582fcb0e895>`__
- Create TLS module lookup cache for new threads
  `6f6274 <https://github.com/mitsuba-renderer/mitsuba3/commit/6f62749d97904471315d2143b96af5ad6548da06>`__

Mitsuba 3.0.0
-------------
*July 20, 2022*

- Initial release
