// Waits for headless Chrome to list its page on the DevTools port (drive-chrome.mjs), and says
// what it saw when it gives up. tools/test_drive_chrome.py runs it without a browser.

const sleep = ms => new Promise(r => setTimeout(r, ms));

// One question to the port: the page, or in words why there is none.
async function ask(port, timeoutMs) {
  try {
    const targets = await (await fetch(`http://127.0.0.1:${port}/json`, { signal: AbortSignal.timeout(timeoutMs) })).json();
    const target = targets.find(t => t.type === 'page');
    return { target, seen: `the port listed no page, only: [${targets.map(t => t.type).join(', ')}]` };
  } catch (error) {
    return { cut: error.name === 'TimeoutError', seen: `the port did not answer (${error.cause?.code ?? error.name})` };
  }
}

// `exited` returns null while Chrome runs, and afterwards how it ended: a dead Chrome opens no
// page, so the wait ends with it.
export async function waitForPage({ port, startMs, pollMs, exited }) {
  const start = Date.now();
  let seen;
  // A question with less than one interval left would end in its own timeout and hide what was seen.
  for (let left = startMs; left >= pollMs && exited() === null; left = start + startMs - Date.now()) {
    const answer = await ask(port, left);
    if (answer.target) return { target: answer.target, waitedMs: Date.now() - start };
    // The last question may be cut by the limit: that must not hide what an earlier one saw.
    seen = answer.cut && seen ? seen : answer.seen;
    await sleep(pollMs);
  }
  const chrome = exited() ?? 'was still running';
  throw new Error(`Chrome opened no page on port ${port} in ${Date.now() - start} ms (limit ${startMs} ms): ${seen ?? 'the port was never asked'}; Chrome ${chrome}`);
}
