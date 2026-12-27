import fs from 'node:fs';
import path from 'node:path';
import assert from 'node:assert/strict';
import {spawnSync} from 'node:child_process';
const base=process.cwd(),test=fs.mkdtempSync(path.join(base,"fake-")),run=path.join(test,"client"),probe=path.join(test,"out"),conf=path.join(test,"launch.json");
let stage="start";try {
  fs.copyFileSync(process.env.MS_BIN,run);
  fs.chmodSync(run,0o700);
  fs.writeFileSync(probe,'#!/bin/sh\nprintf "%s\\0" "$@"\nprintf "===\\0"\n/usr/bin/env -0\n',{mode:0o700});
  const env={PATH:'/usr/bin:/bin',HOME:base,LC_ALL:'C',NO_PROXY:' one,two,one ',no_proxy:'  two,three',HTTPS_PROXY:'http://localhost:3128',GIT_OPTIONAL_LOCKS:'0',ANY_TOOL:'ok=test'};
  const prefixes=["ANTHROPIC_", "OPENAI_", "GEMINI_", "DEEPSEEK_", "OPENROUTER_","MISTRAL_", "KIMI_", "MOONSHOT_", "GROQ_", "XAI_", "TOGETHER_","FIREWORKS_", "AI_GATEWAY_", "OMP_", "PI_"];
  for(let prefix of prefixes) env[prefix+"KEY"]="dummy";
  const config=(baseUrl,command=probe)=>fs.writeFileSync(conf,JSON.stringify({command,baseUrl}),{mode:0o600});
  const call=(args)=>spawnSync(run,args,{env,timeout:3000,encoding:'utf8'});
  const mappings={"qwen-fast":"qwen-fast-pair","qwen-quality":"qwen-quality-pair","glm":"glm-pair","qwen-27b":"qwen-27b-pair","glimmer":"glimmer-pair","qwen4-gufo":"qwen4-gufo-pair","qwen4-uncensored":"qwen4-uncensored-pair","qwen-fast-pair-1m":"qwen-fast-pair","qwen-27b-pair-1m":"qwen-27b-pair","deepseek41-q2-pair":"deepseek41-q2-pair","other/glm":"other/glm"};
  const a=['--mode','rpc-ui','--thinking','max','qwen-fast','проверка с пробелами',''],b=[...a];
  for(let [from,to] of Object.entries(mappings)){
    a.push('--model',from,'--model=station/'+from);
    b.push('--model',to,'--model=station/'+to);
  }
  a.push('--','--model=glm','--model','qwen-27b');b.push('--','--model=glm','--model','qwen-27b');
  for(let host of ['Example.TEST','127.0.0.1','[::1]','[2001:db8::4]']){
    stage='host';
    config("http://"+host+":8001/v1");
    const result=call(a);
    assert.equal(result.status,0);
    const out=result.stdout.split("\0");
    stage="args";
    assert.deepEqual(out.slice(0,out.indexOf("===")),b);
    const x={};for(const item of out.slice(out.indexOf("===")+1)){let i=item.indexOf('=');if(i>0)x[item.slice(0,i)]=item.slice(i+1)}
    stage="env";
    for(const prefix of prefixes)assert.ok(!(prefix+"KEY" in x));
    assert.equal(x.PI_CODING_AGENT_DIR,path.join(test,"home/.omp/agent"));
    assert.equal(x.PI_CONFIG_DIR,path.basename(test)+"/runtime");
    for(const k of ['GIT_OPTIONAL_LOCKS','HTTPS_PROXY','ANY_TOOL','HOME'])assert.equal(x[k],env[k]);
    let raw=host.toLowerCase(),alt=raw.replace(/[\[\]]/g,'');
    assert.equal(x.NO_PROXY,[...new Set(['one','two','three',alt,raw,'localhost','127.0.0.1','::1'])].join(','));
    assert.equal(x.NO_PROXY,x.no_proxy);
  }
  stage="negative";
  for(const [url,cmd]of [['http://host','relative'],
    ['file:///file',probe],
    ['https://invalid@host',probe],
    ['http://host',run],
    ['http://host','/no/command']]){
    config(url,cmd);
    let r=call([]);
    assert.equal(r.status,126);
    assert.equal(r.stdout,'');
    assert(!r.stderr.includes('invalid@'));
  }
  config('http://host');
  fs.chmodSync(conf,0o666);assert.equal(call([]).status,126);
  fs.chmodSync(conf,0o600);fs.writeFileSync(conf,"{");assert.equal(call([]).status,126);
  console.log("OK 4 hosts, 22 selectors, 15 prefixes, 7 rejected");
} catch(e) {console.error("failed",stage,e.code??"input");process.exitCode=1;} finally {fs.rmSync(test,{force:true,recursive:true});}
