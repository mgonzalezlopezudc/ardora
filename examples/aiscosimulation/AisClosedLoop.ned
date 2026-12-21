package ardora.examples.aiscosimulation;

import ardora.applications.ais.measurement.AisMeasurementObserver;
import ardora.applications.aiscosimulation.MaritimeCoSimulationCoordinator;
import inet.common.geometry.common.Wgs84AnchoredGeographicCoordinateSystem;
import ardora.node.ais.AisShoreStation;
import ardora.node.ais.AisVessel;
import ardora.physicallayer.wireless.ais.AisRadioMedium;

// Drives vessel motion from an external controller and records AIS observations. An
// optional extra vessel provides a source of reports for the controlled station.
//
network AisClosedLoop
{
    parameters:
        bool hasSource = default(false); // Add an extra AIS vessel as a report source.
    submodules:
        geographicCoordinateSystem: Wgs84AnchoredGeographicCoordinateSystem;
        radioMedium: AisRadioMedium;
        shore: AisShoreStation {
            parameters:
                mmsi = 1234500;
                @display("i=ardora/detailed/coaststation");
        }
        ship[2]: AisVessel {
            parameters:
                mmsi = 244001001 + index;
                @display("i=ardora/detailed/cargo");
        }
        source: AisVessel if hasSource {
            parameters:
                mmsi = 244001003;
                @display("i=ardora/detailed/fishing");
        }
        measurement: AisMeasurementObserver;
        coordinator: MaritimeCoSimulationCoordinator;
}
