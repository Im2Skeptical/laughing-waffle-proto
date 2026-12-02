// Self-contained SVG for a runAB result: per-pair values of both arms and the
// median paired delta with its interval against zero and the A/A envelope.
const esc = (s) => String(s).replace(/[&<>]/g, (c) => ({ '&': '&amp;', '<': '&lt;', '>': '&gt;' })[c]);
const fmt = (v) => (Math.abs(v) >= 100 ? v.toFixed(1) : v.toPrecision(3));

export function renderChart(result) {
  const names = Object.keys(result.metrics), rowH = 150, width = 980, left = 70, plotW = 560, deltaX = 690, deltaW = 260;
  const height = 60 + names.length * rowH;
  const parts = [`<svg xmlns="http://www.w3.org/2000/svg" width="${width}" height="${height}" font-family="sans-serif" font-size="12">`,
    `<rect width="100%" height="100%" fill="#fbf7ee"/>`,
    `<text x="16" y="24" font-size="16" font-weight="bold">${esc(result.scenario)} ${result.aa ? 'A/A' : 'A/B'}: ${result.pairs} alternating pairs</text>`,
    `<text x="16" y="44" fill="#555">control ${esc(result.identity.control.sha256.slice(0, 12))} (grey), candidate ${esc(result.identity.candidate.sha256.slice(0, 12))} (blue). Right: median paired delta, 95% bootstrap CI, A/A envelope (shaded).</text>`];
  names.forEach((name, row) => {
    const m = result.metrics[name], top = 60 + row * rowH, h = rowH - 40;
    const values = [...m.control, ...m.candidate], lo = Math.min(...values), hi = Math.max(...values);
    const pad = (hi - lo || Math.abs(hi) || 1) * 0.1, y0 = lo - pad, y1 = hi + pad;
    const y = (v) => top + 20 + h - ((v - y0) / (y1 - y0)) * h;
    const x = (i) => left + 20 + (i / Math.max(1, m.pairs - 1)) * (plotW - 40);
    parts.push(`<text x="16" y="${top + 12}" font-weight="bold">${esc(name)} (${m.better} is better) — ${esc(m.verdict)}</text>`,
      `<rect x="${left}" y="${top + 20}" width="${plotW}" height="${h}" fill="none" stroke="#bbb"/>`,
      `<text x="${left - 6}" y="${y(y1) + 4}" text-anchor="end" fill="#555">${fmt(y1)}</text>`,
      `<text x="${left - 6}" y="${y(y0)}" text-anchor="end" fill="#555">${fmt(y0)}</text>`);
    m.control.forEach((v, i) => {
      parts.push(`<line x1="${x(i)}" y1="${y(v)}" x2="${x(i)}" y2="${y(m.candidate[i])}" stroke="#ccc"/>`,
        `<circle cx="${x(i)}" cy="${y(v)}" r="4" fill="#888"/>`,
        `<circle cx="${x(i)}" cy="${y(m.candidate[i])}" r="4" fill="#2a6fdb"/>`);
    });
    const span = Math.max(Math.abs(m.ci.low), Math.abs(m.ci.high), m.envelope ?? 0, Math.abs(m.medianDelta)) * 1.3 || 1;
    const dx = (v) => deltaX + deltaW / 2 + (v / span) * (deltaW / 2), mid = top + 20 + h / 2;
    if (m.envelope !== null) parts.push(`<rect x="${dx(-m.envelope)}" y="${top + 30}" width="${dx(m.envelope) - dx(-m.envelope)}" height="${h - 20}" fill="#e6dcc3"/>`);
    parts.push(`<line x1="${dx(0)}" y1="${top + 24}" x2="${dx(0)}" y2="${top + 16 + h}" stroke="#333" stroke-dasharray="3 3"/>`,
      `<line x1="${dx(m.ci.low)}" y1="${mid}" x2="${dx(m.ci.high)}" y2="${mid}" stroke="#b03a2e" stroke-width="3"/>`,
      `<circle cx="${dx(m.medianDelta)}" cy="${mid}" r="5" fill="#b03a2e"/>`,
      `<text x="${deltaX + deltaW / 2}" y="${top + 34 + h}" text-anchor="middle" fill="#333">Δ ${fmt(m.medianDelta)} [${fmt(m.ci.low)}, ${fmt(m.ci.high)}]${m.envelope === null ? '' : ' env ±' + fmt(m.envelope)}</text>`);
  });
  parts.push('</svg>');
  return parts.join('\n') + '\n';
}
