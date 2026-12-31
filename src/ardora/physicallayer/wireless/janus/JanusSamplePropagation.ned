// SPDX-License-Identifier: LGPL-3.0-or-later
package ardora.physicallayer.wireless.janus;

import inet.physicallayer.wireless.common.propagation.ConstantSpeedPropagation;
import inet.physicallayer.wireless.common.analogmodel.dimensional.DimensionalMediumAnalogModel;

// Pair these modules for receiver-time scheduling of sample bursts.
module JanusSamplePropagation extends ConstantSpeedPropagation
{
    parameters:
        double tailDuration @unit(s) = default(0s); // Additional receiver echo/FIR headroom.
        string soundSpeedProfile = default(""); // CSV depth_m,speed_m_s; straight-line travel time.
        string frequencyAttenuation = default(""); // CSV frequency_hz,attenuation_db_per_km.
        string importedRays = default(""); // CSV delay_s,frequency_hz,gain; absolute path delays.
        bool continuousMotion = default(false); // Evaluate evolving ray geometry throughout the frame.
        double sourceAccelerationX = default(0); // m/s^2; OMNeT++ has no built-in acceleration unit.
        double sourceAccelerationY = default(0); // m/s^2; OMNeT++ has no built-in acceleration unit.
        double sourceAccelerationZ = default(0); // m/s^2; OMNeT++ has no built-in acceleration unit.
        double receiverAccelerationX = default(0); // m/s^2; OMNeT++ has no built-in acceleration unit.
        double receiverAccelerationY = default(0); // m/s^2; OMNeT++ has no built-in acceleration unit.
        double receiverAccelerationZ = default(0); // m/s^2; OMNeT++ has no built-in acceleration unit.
        bool surfaceReflection = default(false); // Flat pressure-release surface image ray.
        double surfaceHeight @unit(m) = default(0m); // z coordinate; endpoints must lie below it.
        double surfaceReflectionCoefficient = default(-1); // Signed pressure coefficient, [-1, 1].
        double surfaceAmplitude @unit(m) = default(0m); // Sinusoidal displacement about surfaceHeight.
        double surfacePeriod @unit(s) = default(8s);
        double bottomHeight @unit(m) = default(-1000m);
        double bottomReflectionCoefficient = default(0); // Zero disables the seabed ray.
        @class(JanusSamplePropagation);
}

module JanusSampleMediumAnalogModel extends DimensionalMediumAnalogModel
{
    parameters:
        @class(JanusSampleMediumAnalogModel);
}
