"""Synthetic medium metadata control wrapped around VII's fixed IV gate."""
import math
import sys
from pathlib import Path
sys.path.insert(0, str(Path(__file__).resolve().parents[2] / 'observatoryvii' / 'channel'))
from calibrate import evaluate

REQUIRED = {'acoustic': ('depth_m','sound_speed_m_s'), 'optical': ('extinction_per_m','alignment_cos'), 'magnetic': ('alignment_cos',)}

def screen(medium, context, manifest, inventory, outcomes):
    if medium not in REQUIRED: raise ValueError('unknown medium')
    for key in REQUIRED[medium]:
        value=context.get(key)
        if isinstance(value,bool) or not isinstance(value,(int,float)) or not math.isfinite(value): raise ValueError('missing or invalid '+key)
        if key=='alignment_cos' and not 0 <= value <= 1: raise ValueError('invalid alignment')
        if key!='alignment_cos' and value <= 0: raise ValueError('nonpositive '+key)
    return evaluate(manifest, inventory, outcomes)
