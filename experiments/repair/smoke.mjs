import {createServer} from "node:http";
import {once} from "node:events";
import {readFileSync as read} from "node:fs";
import assert from "node:assert/strict";
import {run} from "./run.mjs";
const ref=JSON.parse(read(new URL("./reference.json",import.meta.url)));
const tasks=JSON.parse(read(new URL("./cases.json",import.meta.url)));
let count=0;
const server=createServer(async (req,res)=>{
  assert.equal(req.url,"/v1/chat/completions");
  let s="";
  for await(const chunk of req)s+=chunk;
  const v=JSON.parse(s);
  assert.equal(v.max_tokens,3072);
  assert.equal(v.stream,false);
  assert.equal(v.chat_template_kwargs.enable_thinking,false);
  assert.equal(v.messages.length,1);
  assert.ok(v.messages[0].content.endsWith(tasks[count][2]));
  assert.ok(!s.includes(JSON.stringify(tasks[count][3])));
  if(count===tasks.length-1){res.writeHead(500).end();return}
  res.end(JSON.stringify({choices:[{finish_reason:"stop",message:{content:ref[count++]}}],usage:{completion_tokens:10}}));
});
server.listen(0,"127.0.0.1");
await once(server,"listening");
const args={level:"off",budget:3072,model:"test",port:server.address().port};
try{
  for(let index=0;index<tasks.length-1;++index){
    const row=await run({...args,index});
    assert.equal(row.passed,row.total);
    assert.ok(!("patch" in row));
  }
  await assert.rejects(run({...args,index:7}),/HTTP 500/);
  await assert.rejects(run({...args,index:2,port:0}),/invalid/);
} finally {server.close();}
console.log("loopback request, sandbox grader and server error passed");
