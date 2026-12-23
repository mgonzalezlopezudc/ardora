# DBR delivery through a UDP-only gateway

[MarineDbrUdpHandoff.test](MarineDbrUdpHandoff.test) exercises the base observation gateway on a buoy. Enable MaritimeDbrHandoff and loopback support. For an isolation check, disable MaritimeDtnGateway, MaritimeDtnSink, BundleProtocolResearch, MaritimeVdeGateway, Vdes and Ais. The [integrated control](marine-dbr-observation-handoff.md) needs MaritimeDtnGateway and separately checks bundle admission.

```mermaid
sequenceDiagram
    participant S as Source at 120 m
    participant B as DBR sink at 90 m
    participant A as Adapter
    participant G as UDP gateway
    participant R as Local receiver
    loop Sequence 0 at 1 s and sequence 1 at 1.5 s
        S->>B: Acoustic broadcast
        B->>A: Unique observation
        A->>G: Loopback UDP to port 2000
    end
    Note over G: Service opens at 2 s
    alt Lifetime 1 s
        G->>G: Expire sequence 0
        G->>R: Sequence 1 to port 3000
    else Lifetime 2 s
        G->>R: Sequences 0 and 1 to port 3000
    end
```

Both observations must reach the gateway before service opens. At 2 s the first is exactly one second old and the second is half a second old. With a one-second lifetime, forwarding either record would give the same submission count. The receiver must get sequence 1. With a two-second lifetime it must get both records in order.

The probe compares the complete observation at admission and delivery, including source 42, sequence, original creation time and the five bytes of `water`. Loopback isolates queue service from any surface link. This fixture establishes neither long-range delivery nor bundle admission.
