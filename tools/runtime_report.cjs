'use strict';
// Executed only in the reporting job, separate from the WASM execution job.
const fs = require('node:fs');
const {authorizedIssue} = require('./runtime_job.cjs');

async function main() {
  const event = JSON.parse(fs.readFileSync(process.env.GITHUB_EVENT_PATH, 'utf8'));
  if (!authorizedIssue(event)) throw new Error('Unauthorized report target');
  const run = `${process.env.GITHUB_SERVER_URL}/${process.env.GITHUB_REPOSITORY}/actions/runs/${process.env.GITHUB_RUN_ID}`;
  let result = {status: 'runner_failed', error: 'No result artifact; see workflow logs.'};
  const file = process.argv[2];
  if (file && fs.existsSync(file)) {
    if (fs.statSync(file).size > 512 * 1024) throw new Error('Unexpected artifact size');
    result = JSON.parse(fs.readFileSync(file, 'utf8'));
  }
  // Render JSON as inert code, not as commands or Markdown mentions/fences.
  const json = JSON.stringify(result, null, 2).replaceAll('`','\\u0060');
  const clipped = json.length > 42000;
  const body = `## PocketOS Runtime on Demand\n\nStatus: **${['ok','command_failed','rejected_or_faulted','runner_failed'].includes(result.status)?result.status:'unknown'}**\n\n[Workflow and complete result artifact](${run})\n\n\`\`\`json\n${json.slice(0,42000)}\n\`\`\`\n${clipped?'\nOutput shortened; use the complete artifact.':''}`;
  const url = `${process.env.GITHUB_API_URL}/repos/${process.env.GITHUB_REPOSITORY}/issues/${event.issue.number}/comments`;
  const response = await fetch(url,{method:'POST',headers:{Authorization:`Bearer ${process.env.GITHUB_TOKEN}`,'Content-Type':'application/json',Accept:'application/vnd.github+json'},body:JSON.stringify({body})});
  if (!response.ok) throw new Error(`GitHub report failed: ${response.status}`);
  console.log('Result posted to the originating issue');
}
main().catch(error=>{console.error(error.message);process.exitCode=1;});
