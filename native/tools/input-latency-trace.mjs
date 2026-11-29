import assert from 'node:assert/strict';

// Trace IDs are uint64. Keep their full decimal representation for the join.
export function presentationSamples(trace, count) {
  const events = JSON.parse(trace.replace(/("main_frame_id":\s*)(-?\d+)/g, '$1"$2"')).traceEvents;
  const inputs = events.filter(event => event.name.startsWith('n06b-input-'));
  const drawn = events.filter(event => event.name.startsWith('n06b-drawn-'));
  assert.equal(inputs.length, count, 'Missing input trace marks');
  assert.equal(drawn.length, count, 'Missing draw trace marks');
  const { pid, tid } = drawn[0];
  const sameProcess = events.filter(event => event.pid === pid);
  const beginFrames = sameProcess.filter(event =>
    event.tid === tid && event.name === 'ProxyMain::BeginMainFrame' && event.ph === 'X');
  const draws = sameProcess.filter(event => event.name === 'MainFrame.Draw');
  const presentations = sameProcess.filter(event => event.name === 'AnimationFrame::Presentation');
  return Array.from({ length: count }, (_, index) => {
    const input = inputs.find(event => event.name === `n06b-input-${index}`);
    const mark = drawn.find(event => event.name === `n06b-drawn-${index}`);
    const begin = beginFrames.find(event => event.ts <= mark.ts && mark.ts <= event.ts + event.dur);
    const mainFrame = begin?.args.main_frame_pipeline?.main_frame_id;
    if (!mainFrame) return null;
    const draw = draws.find(event =>
      event.ts >= mark.ts && event.args.main_frame_pipeline?.main_frame_id === mainFrame);
    const frame = draw?.args.main_frame_pipeline.last_begin_frame_id_during_first_draw;
    if (!frame) return null;
    const present = presentations.find(event => event.ts >= draw.ts &&
      event.args.begin_frame_id?.sequence_number === frame.sequence_number &&
      event.args.begin_frame_id.source_id === frame.source_id);
    if (!present) return null;
    return {
      presentationMs: (present.ts - input.ts) / 1000,
      drawToPresentationMs: (present.ts - mark.ts) / 1000,
    };
  });
}
