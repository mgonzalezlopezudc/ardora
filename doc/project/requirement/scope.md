# What a maritime model must preserve

ARDORA supports reproducible studies of communication at sea and its effects
on missions. A classroom example may use a perfect sensor. A navigation
study using that example must say which decisions can see perfect position.

Apply these requirements to the parts of a change that affect them.

| Requirement | Acceptance question |
|---|---|
| R-Composition | Can a scenario load the maritime model with the supported upstream INET build and declared optional features? |
| R-Protocol | Can a peer observe the specified bytes, timing and state transitions for the claimed profile, including rejected inputs? |
| R-Physics | Can an independent calculation or reference reproduce the observable within a justified tolerance over the stated range? |
| R-Delivery | Can the investigator distinguish local service success from a unique destination receipt? |
| R-Information | Can each controller obtain its inputs through the declared sensors, local state or messages at decision time? |
| R-Reproduction | Can another investigator identify inputs, select the same runs, repeat the reduction and judge the same claim? |

State exclusions alongside each claim. A packet simulation can establish
frame timing without resolving a waveform. A successful mission in one
geometry establishes feasibility for those inputs. Estimating reliability
over a region needs a sampling design for geometries and conditions.

When proposing broader support, identify the new observable, the previous
limit and the test that distinguishes them. Keep proposed behavior out of
the supported profile until the evidence is available.
