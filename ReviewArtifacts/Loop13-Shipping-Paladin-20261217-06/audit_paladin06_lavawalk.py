from pathlib import Path
import json,hashlib,re
root=Path('.').resolve()
base=root/'Saved/Loop13-Shipping-Paladin-20261217-06ShippingRehearsalProfile/Saved/SaveGames'
for p in [base/'NativeWadCampaignL60ReadyReview.sav',*base.glob('NativeWadProgress_84D984*.sav')]:
 b=p.read_bytes();a=b.index(b'WadHealth=');options=b[a:b.index(b'\0',a)].decode();t=dict(x.split('=',1) for x in options.split('?') if '=' in x)
 magic=int(t['WadAttributes'].split(',')[2]);level=int(t['WadLevel']);threshold=max(0,magic-15+2*level);chance=(min(99,threshold)+1)/100
 print(json.dumps({'file':str(p),'sha256':hashlib.sha256(b).hexdigest(),'attributes':t['WadAttributes'],'magic_base':magic,'level':level,'class':t['WadClass'],'mana':t['WadMana'],'successful_casts':t.get('WadCasts'),'owned_effects':t.get('WadOwnedEffects'),'status_tokens':{k:v for k,v in t.items() if k.startswith('WadEffect')},'threshold_without_magic_modifier':threshold,'success_probability_without_magic_modifier':chance,'sixteen_independent_failures_probability':(1-chance)**16,'expected_attempts':1/chance}))
