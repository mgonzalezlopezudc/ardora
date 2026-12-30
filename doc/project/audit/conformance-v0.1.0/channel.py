"""Generate an isolated third-broadcast comparison from the v0.1.0 load probe."""
from pathlib import Path
import sys
from hashlib import sha256

suite = Path(sys.argv[1]) / "tests/protocol/vdes"


def pinned(name, digest):
    data = (suite / name).read_bytes()
    if sha256(data).hexdigest() != digest:
        sys.exit(f"Expected v0.1.0 {name}")
    return data.decode()


source = pinned("AsmAccessTestSupport.h", "4240fa5d87c5adac0d3de4de4a9a2361a85b9fdfe3e8dd43f210d8337f5a8371")
source = source.replace("(included ? 225 : 224)", "loadSlots")
source = source.replace('if (scenario == "channel")\n                    socket.broadcast(15',
                        'if (scenario == "channel" || scenario == "quietWindow")\n                    socket.broadcast(15')
source = source.replace('sent.size() == 2 && loadSent == loadSlots && earlyLoad',
                        'sent.size() == 3 && loadSent == loadSlots && earlyLoad')
source = source.replace('sent.front().frequency == Hz(161950000) && sent.back().frequency == Hz(162000000)',
                        'sent[0].frequency == Hz(161950000) && sent[1].frequency == Hz(162000000) && sent[2].frequency == Hz(161950000)')
check = 'ASM_CHECK(sent[1].start >= deadline && sent[1].start < deadline + SimTime(60) / 2250);'
if source.count(check) != 1:
    sys.exit("Unexpected load-window probe")
source = source.replace(check, check + """
            // Recompute the window at the second completion on both channels.
            const auto first = VdesSlotClock().slotAt(sent[1].end) - 2249;
            for (int channel = 0; channel < 2; ++channel)
                count[channel] = std::distance(detectedLoad[channel].lower_bound(first), detectedLoad[channel].lower_bound(first + 2250));
            ASM_CHECK(count[0] == loadSlots && count[1] == 1);
            const auto next = sent[1].end + SimTime(1);
            ASM_CHECK(sent[2].start >= next && sent[2].start < next + SimTime(60) / 2250);""")
fixture = pinned("M20922AsmLoadWindow.test", "7aad49bf3de7cecb24484ce08c0534c94bd3f15c0d881ae3250c2fda21e13cd9")
fixture = fixture.replace(fixture.splitlines()[1], "Time three broadcasts against separate channel loads.")
fixture = fixture.replace('AsmAccessTestSupport.h', 'ThirdBroadcast.h').replace('0..7', '0..1')
fixture = fixture.replace('total 8, successful 8', 'total 2, successful 2')
fixture = fixture.replace('${pattern=0..1}', '0').replace('${pattern} == 6 ? 222 : ${pattern} == 7 ? 223 : 224',
                                                       '${load=224,225}')
with (suite / "ThirdBroadcast.h").open("x") as out:
    out.write(source)
with (suite / "ThirdBroadcast.test").open("x") as out:
    out.write(fixture)
