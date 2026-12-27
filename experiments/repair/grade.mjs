// Isolate each assertion in a fresh QuickJS VM, compiled to WebAssembly.
// The guest receives no host I/O, timers, environment, filesystem or module loader.
import {getQuickJS} from "quickjs-emscripten";
import {readFileSync as read} from "node:fs";
import {isDeepStrictEqual as equal} from "node:util";
import assert from "node:assert/strict";
const engine=await getQuickJS();
const tasks=JSON.parse(read(new URL("./cases.json",import.meta.url)));
export function grade(text,task) {
 const block=text.match(/^\s*\x60\x60\x60(?:js|javascript)?\s*\n([\s\S]*?)\n\x60\x60\x60\s*$/i);
 const patch=(block?block[1]:text).trim();
 const failures=[];
 const tests=tasks[task][3];
 if(!patch || patch.length>24576)return {passed:0,total:tests.length,kind:"empty/size"};
 for(const [index,[input,expected]] of tests.entries()){
  const rt=engine.newRuntime();
  rt.setMemoryLimit(12*1024*1024);
  rt.setMaxStackSize(256*1024);
  const end=performance.now()+120;
  rt.setInterruptHandler(()=>performance.now()>=end);
  const vm=rt.newContext();
  try{
   const expression="(()=>{const parse=JSON.parse,encode=JSON.stringify;const value=parse("+JSON.stringify(JSON.stringify(input))+");const solve=(()=>{\n"+patch+"\n;return solve;})();const output=solve(value);return encode([output,value,output===undefined])})()";
   const response=vm.evalCode(expression,"answer.js",{type:"global"});
   if(response.error){response.error.dispose();failures.push(index);continue}
   const value=response.value;
   try{
    if(vm.typeof(value)!=="string"){failures.push(index);continue}
    const answer=vm.getString(value);
    if(answer.length>32768){failures.push(index);continue}
    const actual=JSON.parse(answer);
    if(!equal(actual,[expected,input,false]))failures.push(index);
   }finally{value.dispose()}
  }catch{failures.push(index)}
  finally{vm.dispose();rt.dispose()}
 }
 return {passed:tests.length-failures.length,total:tests.length,failures};
}
import {pathToFileURL} from "node:url";
if(process.argv[1] && import.meta.url === pathToFileURL(process.argv[1]).href){
if(process.argv[2]==="--check"){
 const refs=JSON.parse(read(new URL("./reference.json",import.meta.url)));
 tasks.forEach(([name,_,old],i)=>{
  const before=grade(old,i),after=grade(refs[i],i);
  console.log(name,before.passed,after.passed,after.total,after.failures);
  assert(before.passed<before.total);assert.equal(after.passed,after.total);
 });
 assert.equal(grade("function solve(){while(true){}}",0).passed,0);
 assert.equal(grade("function solve(){return require('fs')}",0).passed,0);
}else{
 for(const file of process.argv.slice(2)){
  const {level,index,task,finish,tokens,seconds,thought,patch}=JSON.parse(read(file));
  assert.equal(tasks[index][0],task);
  const result=grade(patch,index);
  console.log(JSON.stringify({level,index,task,finish,tokens,seconds,thought,...result}));
 }
}
}
