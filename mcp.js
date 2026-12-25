// mcp.js : calls a tool of the running game and prints its answer; pictures go to shots\
//   node mcp.js                              the list of tools
//   node mcp.js console "r2_sun off"         one value goes to the tool's first argument
//   node mcp.js log lines=200 filter=error
// MCP_PORT=3738 talks to a copy started with -mcp_port 3738
const fs = require('fs'), path = require('path');
const post = async (method, params) => {
  const answer = await fetch(`http://127.0.0.1:${process.env.MCP_PORT || 3737}/`, { method: 'POST', headers: { 'Content-Type': 'application/json' },
    body: JSON.stringify({ jsonrpc: '2.0', id: 1, method, params }) });
  const reply = await answer.json();
  if (reply.error) throw new Error(reply.error.message);
  return reply.result;
};
(async () => {
  const [name, ...rest] = process.argv.slice(2);
  const { tools } = await post('tools/list');
  if (!name) { for (const t of tools) console.log(`${t.name}(${Object.keys(t.inputSchema.properties).join(', ')}): ${t.description}`); return; }
  const properties = tools.find(t => t.name === name)?.inputSchema.properties ?? {};
  const args = {};
  for (const word of rest) {
    const key = Object.keys(properties).find(k => word.startsWith(k + '='));
    const value = key ? word.slice(key.length + 1) : word;
    const to = key ?? Object.keys(properties)[0];
    args[to] = properties[to]?.type === 'integer' ? Number(value) : value;
  }
  const result = await post('tools/call', { name, arguments: args });
  for (const item of result.content) {
    if (item.type !== 'image') { console.log(item.text.trimEnd()); continue; }
    fs.mkdirSync(path.join(__dirname, 'shots'), { recursive: true });
    const file = path.join(__dirname, 'shots', `mcp_${new Date().toISOString().slice(11, 23).replace(/[:.]/g, '')}.jpg`);
    fs.writeFileSync(file, Buffer.from(item.data, 'base64')); console.log(file);
  }
  if (result.isError) process.exitCode = 1;
})().catch(e => { console.error(e.cause?.code === 'ECONNREFUSED' ? 'the game is not running (nothing listens on 3737)' : e.message); process.exitCode = 1; });
