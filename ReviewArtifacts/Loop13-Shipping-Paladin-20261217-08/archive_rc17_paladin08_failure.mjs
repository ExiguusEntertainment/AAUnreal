import fs from 'node:fs/promises';
import path from 'node:path';
import crypto from 'node:crypto';
import zlib from 'node:zlib';
const root='F:/lshields/UnrealAA/UnrealAA';
const name='Loop13-Shipping-Paladin-20261217-08';
const proof=path.join(root,'ReviewArtifacts',name);
const profile=path.join(root,'Saved',name+'ShippingRehearsalProfile');
const archive=path.join(proof,'Archive');
const read=async p=>JSON.parse((await fs.readFile(p,'utf8')).replace(/^\uFEFF/,''));
const hash=b=>crypto.createHash('sha256').update(b).digest('hex');
function need(ok,message){if(!ok)throw Error(message);}
async function walk(dir){let out=[];for(const ent of await fs.readdir(dir,{withFileTypes:true})){const p=path.join(dir,ent.name);if(ent.isDirectory())out.push(...await walk(p));else if(ent.isFile())out.push(p);else throw Error('Unexpected non-file '+p);}return out.sort();}
const invocation=await read(path.join(proof,'Invocation.json'));
const report=await read(path.join(profile,'Saved/ShippingRehearsal.json'));
const observer=await read(path.join(profile,'Saved/ShippingRehearsal/Loop13-campaign-state.json'));
const exit=await read(path.join(proof,'Campaign-exit.json'));
const process=await read(path.join(proof,'Campaign-process.json'));
const launch=await read(process.launchRecord);
need(report.passed===false&&observer.passed===false&&observer.complete===false,'Not an actual incomplete native failure');
need(report.map==='L73'&&report.driver_point===79&&report.class===8,'Actual failure identity differs');
need(observer.observed_defeats.length===1&&observer.observed_defeats[0].revived===false&&observer.observed_defeats[0].xp===600664,'Actual defeat differs');
need(exit.timedOut===false&&exit.forcedStop===false&&exit.processId===process.processId,'Actual exit differs');
need(invocation.initiallyEmpty===true&&invocation.configuration==='Shipping'&&invocation.characterClass==='Paladin','Not fresh Shipping Paladin input');
need(process.launchExecutableSha256.toLowerCase()===invocation.executableSha256.toLowerCase()&&launch.executableSha256.toLowerCase()===invocation.executableSha256.toLowerCase(),'Launched payload mismatch');
need(hash(await fs.readFile(invocation.executable))===invocation.executableSha256.toLowerCase(),'Original executable changed');
for(const row of invocation.archiveFiles)need(hash(await fs.readFile(row.Path))===row.Hash.toLowerCase(),'Original package archive changed '+row.Path);
const savedFiles=await walk(profile);
const metadataFiles=await walk(proof);
const sources=[...savedFiles.map(p=>[p,path.join('Profile',path.relative(profile,p))+'.gz']),...metadataFiles.map(p=>[p,path.join('Evidence',path.relative(proof,p))+'.gz'])];
const packageRoot=path.dirname(path.dirname(path.dirname(path.dirname(invocation.executable))));
const releasePath=path.join(packageRoot,'ReleaseBuild.json');
need(hash(await fs.readFile(releasePath))===invocation.packageManifestSha256.toLowerCase(),'Release manifest differs');
sources.push([releasePath,path.join('Inputs','ReleaseBuild.json.gz')]);
sources.push([process.launchRecord,path.join('Inputs','LaunchRecord.json.gz')]);
await fs.mkdir(archive); // Exclusive directory identity: never merge/overwrite.
const files=[];
for(const [source,relative] of sources){const raw=await fs.readFile(source),before=hash(raw),gz=zlib.gzipSync(raw,{mtime:0});const destination=path.join(archive,relative);await fs.mkdir(path.dirname(destination),{recursive:true});await fs.writeFile(destination,gz,{flag:'wx'});need(hash(await fs.readFile(source))===before,'Input changed while preserving '+source);files.push({source:path.relative(root,source),archive:path.relative(proof,destination),bytes:raw.length,sha256:before,archiveSha256:hash(gz)});}
const after=await walk(profile);need(JSON.stringify(after)===JSON.stringify(savedFiles),'Profile file set changed during preservation');
for(const p of after){const entry=files.find(x=>x.source===path.relative(root,p));need(entry&&hash(await fs.readFile(p))===entry.sha256,'Profile changed after preservation '+p);}
const history=(await fs.readFile(path.join(proof,'Campaign-progress.jsonl'),'utf8')).replace(/^\uFEFF/,'').split(/\r?\n/).filter(Boolean).map(JSON.parse);
const l73=history.filter(x=>x.map==='L73');
const sample=x=>({utc:x.utc,point:x.next_point,health:x.health,mana:x.mana,food:x.food,water:x.water,poison:x.poison,movement_mode:x.movement_mode,position:x.position,counts:Object.fromEntries([800,801,805,362,370].map(t=>[t,x.inventory_types.filter(v=>v===t).length])),runes:x.owned_rune_indices});
const summary={schema:1,passed:false,complete:false,nativeSemanticFailure:true,scope:'Incomplete fresh RC17 Paladin08 campaign. Full profile/evidence preserved, not acceptance; separate earned diagnostics do not replace this failed attempt.',failure:report.failure,map:report.map,routePoint:report.driver_point,reportedPostDefeatHealth:report.health,reportedPostDefeatMana:report.mana,postDefeatVitalsQualification:'Positive final report vitals do not prove revival; independent observer records the actual defeat with revived=false.',successfulQuests:[...new Set(observer.returns.filter(x=>x.succeeded).map(x=>x.quest))],uniqueMaps:[...new Set(observer.maps)].sort((a,b)=>a-b),mapVisits:observer.maps.length,observedDefeats:observer.observed_defeats,priorObservedDefeats:0,sourceCommit:invocation.packageSourceCommit,executableSha256:invocation.executableSha256,originalPackageHashesMatch:true,originalProfileUnchanged:true,preservedProfileFileCount:savedFiles.length,allProfileFilesBeforeAfterHashMatched:true,failureAliasPresent:after.some(x=>path.basename(x)==='NativeWadCampaignFailureReview.sav'),nativeExit:exit,lastL73Samples:l73.slice(-3).map(sample),resourceQualification:'No stock shortage is established. Exact last actual point77 contains HP2850/MP3407; sampled inventory counts and food/water are retained below. No unsampled use/damage event is invented.',auraQualification:'Shipping telemetry omits timed resistance powers/durations and per-hit masks. Exact saved AllPotions bytes match the prior earned Expiry03 source and contain no timed owned effects; earlier Potions alias does contain spell97. This does not establish the ward state or lethal element at the unsampled defeat interval.',progressCoverageQualification:`${exit.progressCollection.snapshots} actual snapshots retained. Collector complete=${exit.progressCollection.complete}; ${exit.progressCollection.errors.length} sharing/read error(s) retained in native exit. Last retained point77 precedes native defeatpoint79; no unseen interval is fabricated.`,files};
await fs.writeFile(path.join(proof,'FailureSummary.json'),JSON.stringify(summary,null,2)+'\n',{flag:'wx'});
console.log(JSON.stringify({proof,profileFiles:savedFiles.length,archives:files.length,summary:'FailureSummary.json',uniqueMaps:summary.uniqueMaps.length,quests:summary.successfulQuests}));
