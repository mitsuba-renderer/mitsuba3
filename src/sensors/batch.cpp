#include <mitsuba/core/fwd.h>
#include <mitsuba/core/properties.h>
#include <mitsuba/render/fwd.h>
#include <mitsuba/render/sensor.h>

NAMESPACE_BEGIN(mitsuba)

/**!

.. _sensor-batch:

Batch sensor (:monosp:`batch`)
--------------------------------------------

.. pluginparameters::

 * - srf
   - |spectrum|
   - Sensor Response Function that defines the :ref:`spectral sensitivity <explanation_srf_sensor>`
     of the sensor (Default: :monosp:`none`)

This meta-sensor groups multiple sub-sensors so that they can be rendered
simultaneously. This reduces tracing overheads in applications that need to
render many viewpoints, particularly in the context of differentiable
rendering.

This plugin can currently only be used in path tracing-style integrators, and
it is incompatible with the particle tracer. The horizontal resolution of the
film associated with this sensor must be a multiple of the number of
sub-sensors. In addition, all of the sub-sensors' films, samplers and shutter
timings are typically ignored and superseded by the film, sampler and shutter
timings specified for the `batch` sensor itself.

.. tabs::
    .. code-tab:: xml
        :name: batch-sensor

        <sensor type="batch">
            <!-- Two perpendicular viewing directions -->
            <sensor name="sensor_1" type="perspective">
                <float name="fov" value="45"/>
                <transform name="to_world">
                    <lookat origin="0, 0, 1" target="0, 0, 0" up="0, 1, 0"/>
                </transform>
            </sensor>
            <sensor name="sensor_2" type="perspective">
                <float name="fov" value="45"/>
                <transform name="to_world">
                    <look_at origin="1, 0, 0" target="1, 2, 1" up="0, 1, 0"/>
                </transform>
            </sensor>
            <!-- film -->
            <!-- sampler -->
        </sensor>

    .. code-tab:: python

        'type': 'batch',
        # Two perpendicular viewing directions
        'sensor1': {
            'type': 'perspective',
            'fov': 45,
            'to_world': mi.ScalarAffineTransform4f().look_at(
                origin=[0, 0, 1],
                target=[0, 0, 0],
                up=[0, 1, 0]
            )
        },
        'sensor2': {
            'type': 'perspective',
            'fov': 45,
            'to_world': mi.ScalarAffineTransform4f().look_at(
                origin=[1, 0, 0],
                target=[0, 0, 0],
                up=[0, 1, 0]
            ),
        }
        'film_id': {
            'type': '<film_type>',
            # ...
        },
        'sampler_id': {
            'type': '<sampler_type>',
            # ...
        }
*/

MI_VARIANT class BatchSensor final : public Sensor<Float, Spectrum> {
public:
    MI_IMPORT_BASE(Sensor, m_film, m_shape, m_needs_sample_3, sample_wavelengths)
    MI_IMPORT_TYPES(Shape, SensorPtr)

    BatchSensor(const Properties &props) : Base(props) {
        for (auto &prop : props.objects()) {
            if (Base *sensor = prop.try_get<Base>()) {
                m_sensors.push_back(sensor);
            } else if (Shape *shape = prop.try_get<Shape>()) {
                if (shape->is_sensor()) {
                    // Inner sensors only have a weak ref to any parent shape
                    // to make sure lifetime of shapes are at least that of
                    // batch sensor
                    m_shapes.push_back(shape);
                    m_sensors.push_back(shape->sensor());
                } else {
                    Throw("BatchSensor: shapes can only be specified as "
                          "children if a sensor is associated with them!");
                }
            }
        }

        if (m_sensors.empty())
            Throw("BatchSensor: at least one child sensor must be specified!");

        m_needs_sample_3 = false;
        for (auto &sensor : m_sensors)
            m_needs_sample_3 |= sensor->needs_aperture_sample();

        m_sensors_dr = dr::load<DynamicBuffer<SensorPtr>>(m_sensors.data(),
                                                          m_sensors.size());
        update_film();
    }

    void parameters_changed(const std::vector<std::string> &keys) override {
        Base::parameters_changed(keys);
        if (keys.empty() || string::contains(keys, "film"))
            update_film();
    }

    void update_film() {
        ScalarVector2u size = m_film->size();
        uint32_t sub_size = size.x() / (uint32_t) m_sensors.size();
        if (sub_size * (uint32_t) m_sensors.size() != size.x())
            Throw("BatchSensor: the horizontal resolution (currently %u) must "
                  "be divisible by the number of child sensors (%zu)!",
                  size.x(), m_sensors.size());

        ScalarPoint2u child_size(sub_size, size.y());
        for (auto &sensor : m_sensors) {
            if (dr::any(sensor->film()->size() != child_size) ||
                dr::any(sensor->film()->crop_size() != child_size)) {
                sensor->film()->set_size(child_size);
                sensor->parameters_changed();
            }
        }

        // Use the original u * count mapping across the full width. Within
        // a crop, keep horizontal coordinates in pixels until view selection.
        auto crop = m_film->crop_size();
        auto offset = m_film->crop_offset();
        bool full = crop.x() == size.x();
        m_view_width = full ? 1u : sub_size;
        m_scale = Vector2f(full ? (uint32_t) m_sensors.size() : crop.x(),
                           (ScalarFloat) crop.y() / size.y());
        m_offset = Vector2f(offset.x(), (ScalarFloat) offset.y() / size.y());
        dr::make_opaque(m_scale, m_offset, m_view_width);
    }

    virtual std::pair<Ray3f, Spectrum>
    sample_ray(Float time, Float wavelength_sample,
               const Point2f &position_sample, const Point2f &aperture_sample,
               Mask active = true) const override {
        MI_MASKED_FUNCTION(ProfilerPhase::EndpointSampleRay, active);

        // Adding the offset before rounding could move the sample just
        // left of a view boundary into the next view.
        Float x = position_sample.x() * m_scale.x();
        UInt32 column = UInt32(dr::maximum(dr::floor(x) + m_offset.x(), 0.f));
        UInt32 index = dr::minimum(column / m_view_width,
                                   (uint32_t) (m_sensors.size() - 1));
        SensorPtr sensor = dr::gather<SensorPtr>(m_sensors_dr, index, active);

        Float start = Float(index * m_view_width) - m_offset.x();
        Point2f position_sample_2((x - start) / Float(m_view_width),
                                  dr::fmadd(position_sample.y(), m_scale.y(),
                                           m_offset.y()));

        auto [ray, spec] =
            sensor->sample_ray(time, wavelength_sample, position_sample_2,
                               aperture_sample, active);

        // The `m_last_index` variable **needs** to be updated after the
        // virtual function call above. In recorded JIT modes, the tracing will
        // also cover this function and hence overwrite `m_last_index` as part
        // of that process. To "undo" that undesired side_effect, we must
        // update `m_last_index` after that virtual function call.
        m_last_index = index;

        return { ray, spec };
    }

    std::pair<DirectionSample3f, Spectrum>
    sample_direction(const Interaction3f &it, const Point2f &sample, Mask active) const override {
        DirectionSample3f result_1 = dr::zeros<DirectionSample3f>();
        Spectrum result_2 = dr::zeros<Spectrum>();

        // The behavior of random sampling a sensor instead of
        // querying `m_last_index` is useful for ptracer rendering. But it
        // is not desired if we call `sensor.sample_direction()` to
        // re-attach gradients. We detect the latter case by checking if
        // `it` has gradient tracking enabled.

        if (dr::grad_enabled(it)) {
            for (size_t i = 0; i < m_sensors.size(); ++i) {
                Mask active_i = active && (m_last_index == i);
                auto [rv_1, rv_2] =
                    m_sensors[i]->sample_direction(it, sample, active_i);
                rv_1.uv.x() += i * m_sensors[i]->film()->size().x();
                result_1[active_i] = rv_1;
                result_2[active_i] = rv_2;
            }
        } else {
            // Randomly sample a valid connection to a sensor
            Point2f sample_(sample);
            UInt32 valid_count(0u);

            for (size_t i = 0; i < m_sensors.size(); ++i) {
                auto [rv_1, rv_2] =
                    m_sensors[i]->sample_direction(it, sample_, active);
                rv_1.uv.x() += i * m_sensors[i]->film()->size().x();

                Mask active_i = active && (rv_1.pdf != 0.f);
                valid_count += dr::select(active_i, 1u, 0u);

                // Should we put this sample into the reservoir?
                Float  idx_f = sample_.x() * valid_count;
                UInt32 idx_u = UInt32(idx_f);
                Mask   accept = active_i && (idx_u == valid_count - 1u);

                // Reuse sample_.x
                sample_.x() = dr::select(active_i, idx_f - idx_u, sample_.x());

                // Update the result
                result_1[accept] = rv_1;
                result_2[accept] = rv_2;
            }

            // Account for reservoir sampling probability
            Float reservoir_pdf = dr::select(valid_count > 0u, valid_count, 1u) / (ScalarFloat) m_sensors.size();
            result_1.pdf /= reservoir_pdf;
            result_2 *= reservoir_pdf;
        }


        return { result_1, result_2 };
    }

    Float pdf_direction(const Interaction3f &it, const DirectionSample3f &ds,
                        Mask active) const override {
        Float result = dr::zeros<Float>();
        for (size_t i = 0; i < m_sensors.size(); ++i) {
            Mask active_i = active && (m_last_index == i);
            dr::masked(result, active_i) = m_sensors[i]->pdf_direction(it, ds, active_i);
        }
        return result;
    }

    Spectrum eval(const SurfaceInteraction3f &si, Mask active) const override {
        Spectrum result = dr::zeros<Spectrum>();
        for (size_t i = 0; i < m_sensors.size(); ++i) {
            Mask active_i = active && (m_last_index == i);
            result[active_i] = m_sensors[i]->eval(si, active_i);
        }
        return result;
    }

    ScalarBoundingBox3f bbox() const override {
        ScalarBoundingBox3f result;
        for (size_t i = 0; i < m_sensors.size(); ++i)
            result.expand(m_sensors[i]->bbox());
        return result;
    }

    void traverse(TraversalCallback *cb) override {
        Base::traverse(cb);
        std::string id;
        for(size_t i = 0; i < m_sensors.size(); i++) {
            id = m_sensors.at(i)->id();
            if (id.empty() || string::starts_with(id, "_unnamed_"))
                id = "sensor" + std::to_string(i);
            cb->put(id, m_sensors.at(i), ParamFlags::NonDifferentiable);
        }
    }

    void traverse_cb(void *payload, const dr::TraverseVisitor &cb) override {
        // Only traverse the scene for frozen functions, since accidentally
        // traversing the scene in loops or vcalls can cause errors with variable
        // size mismatches, and backpropagation of gradients.
        if (cb.role != dr::TraverseRole::Freeze)
            return;

        Base::traverse_cb(payload, cb);
        dr::traverse_fn(m_view_width, payload, cb, "m_view_width");
        dr::traverse_fn(m_scale, payload, cb, "m_scale");
        dr::traverse_fn(m_offset, payload, cb, "m_offset");
        dr::traverse_fn(m_sensors_dr, payload, cb, "m_sensors_dr");
        dr::traverse_fn(m_sensors, payload, cb, "m_sensors");
    }

    MI_DECLARE_CLASS(BatchSensor)
private:
    std::vector<ref<Shape>> m_shapes;
    std::vector<ref<Base>> m_sensors;
    DynamicBuffer<SensorPtr> m_sensors_dr;
    UInt32 m_view_width;
    Vector2f m_scale, m_offset;
    mutable UInt32 m_last_index;
};

MI_EXPORT_PLUGIN(BatchSensor)
NAMESPACE_END(mitsuba)
