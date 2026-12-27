#!/usr/bin/env python3
"""Small controls for scorer boundaries and interventions."""
from shore import replay

def main():
    events={0:(10,0)}
    flags=[(10,17,10),(10,18,10)]
    hits,warnings,candidates,suppressed=replay(900,flags,events,2,6,2)
    assert hits=={0} and len(warnings)==1 and candidates[0]==1 and suppressed[0]==0
    assert replay(900,flags[:1],events,2,6,2)[0]==set()
    assert replay(900,flags[:1],events,2,6,1)[0]=={0}
    delayed=[(12,17,10),(12,18,10)]
    assert replay(900,delayed,events,2,6,2)[0]==set()
    assert replay(900,delayed,events,12,6,2)[0]=={0}
    # No phantom neighbor from the initial sentinel under the relaxed age.
    assert replay(900,[(0,17,0)],events,12,6,2)[1]==[]
    # A prior warning in the same sector suppresses the event pair.
    prior=[(9,24,9),(9,25,9)] + flags
    hits,warnings,candidates,suppressed=replay(900,prior,events,2,6,2)
    assert hits==set() and candidates[0] and candidates[0]==suppressed[0]
    assert replay(900,prior,events,2,0,2)[0]=={0}
    print('shore controls passed')

if __name__=='__main__': main()
