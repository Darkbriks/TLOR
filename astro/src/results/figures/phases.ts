import * as Plot from '@observablehq/plot';
import { formatNs } from '../labels.ts';
import type { Call, Row } from '../model.ts';
import { phaseLayout, resolveScale, siblingGroups, topLevelComparison, type PhaseCell, type ScaleChoice } from '../phases.ts';
import { BLUES, plotStyle, seriesColour, svgText, textWidth, type Figure } from './common.ts';
import { appendLegend, legendHeight } from './legend.ts';

const axis = { labelAnchor: 'center', labelArrow: 'none' } as const;

export function phaseIcicle(call: Call, choice: ScaleChoice): Figure {
    return (o) => {
        const scale = resolveScale(choice, siblingGroups(call));
        const cells = phaseLayout(call, scale);
        const depth = Math.max(...cells.map((c) => c.depth)) + 1;
        const side = o.fontSize * 1.5;
        const plotWidth = o.width - 2 * side;
        const totalMs = call.wall_ns / 1e6;
        const x = (t: number) => (scale === 'linear' ? t * totalMs : t);
        const label = (c: PhaseCell) => {
            const room = (c.x1 - c.x0) * plotWidth - 8;
            const full = `${c.name} (${formatNs(c.total_ns)})`;
            if (textWidth(full, o) <= room) return full;
            return textWidth(c.name, o) <= room ? c.name : '';
        };
        const fill = (c: PhaseCell) => BLUES[Math.min(c.depth, BLUES.length - 1)];
        const ink = (c: PhaseCell) => (Math.min(c.depth, BLUES.length - 1) < 3 ? '#0b0b0b' : '#ffffff');
        const labelled = cells.map((c) => ({ ...c, text: label(c) })).filter((c) => c.text !== '');
        const marks: Plot.Markish[] = [
            Plot.rect(cells, { x1: (c: PhaseCell) => x(c.x0), x2: (c: PhaseCell) => x(c.x1), y1: 'depth', y2: (c: PhaseCell) => c.depth + 1, fill, inset: 0.5 }),
            Plot.text(labelled, { x: (c: PhaseCell) => x((c.x0 + c.x1) / 2), y: (c: PhaseCell) => c.depth + 0.5, text: 'text', fill: ink }),
        ];
        if (!o.print) {
            marks.push(
                Plot.tip(
                    cells,
                    Plot.pointer({
                        x: (c: PhaseCell) => x((c.x0 + c.x1) / 2),
                        y: (c: PhaseCell) => c.depth + 0.5,
                        title: (c: PhaseCell) => `${c.path}\n${formatNs(c.total_ns)} (${(c.share * 100).toFixed(1)} % of parent)`,
                    }),
                ),
            );
        }
        const rowHeight = o.fontSize * 2.2;
        const bottom = scale === 'linear' ? o.fontSize * 3 : o.fontSize * 2;
        const svg = Plot.plot({
            width: o.width,
            height: depth * rowHeight + bottom + 2,
            marginLeft: side,
            marginRight: side,
            marginTop: 2,
            marginBottom: bottom,
            style: plotStyle(o),
            x: scale === 'linear' ? { domain: [0, totalMs], label: 'Time (ms)', ...axis } : { domain: [0, 1], axis: null },
            y: { domain: [depth, 0], axis: null },
            marks,
        }) as SVGSVGElement;
        if (scale === 'log') {
            svg.append(svgText(side, depth * rowHeight + o.fontSize * 1.4 + 2, 'Widths compressed on a log scale; labels give the times.', o));
        }
        return svg;
    };
}

interface PhaseDatum {
    phase: string;
    row: string;
    name: string;
    total_ns: number;
    ms: number;
}

export function phaseBars(rows: Row[], slots: ReadonlyMap<string, number>, choice: ScaleChoice): Figure {
    return (o) => {
        const all: PhaseDatum[] = topLevelComparison(rows).map((e) => ({ ...e, ms: e.total_ns / 1e6 }));
        const scale = resolveScale(choice, [all.map((d) => d.total_ns)]);
        const data = scale === 'log' ? all.filter((d) => d.ms > 0) : all;
        const phases = [...new Set(all.map((d) => d.phase))];
        const entries = rows.map((r) => ({ label: r.name, colour: seriesColour(slots, r.id, o) }));
        const top = legendHeight(entries, o) + o.fontSize;
        const barHeight = o.fontSize * 1.3;
        const marginLeft = Math.max(0, ...phases.map((p) => textWidth(p, o))) + o.fontSize;
        const colour = (d: PhaseDatum) => seriesColour(slots, d.row, o);
        const ink = o.print ? 'black' : 'currentColor';
        const values = Plot.text(data, {
            x: 'ms',
            y: 'row',
            fy: 'phase',
            text: (d: PhaseDatum) => formatNs(d.total_ns),
            textAnchor: 'start',
            dx: scale === 'log' ? o.fontSize * 0.8 : 4,
            fill: ink,
        });
        const marks: Plot.Markish[] =
            scale === 'log'
                ? [Plot.dot(data, { x: 'ms', y: 'row', fy: 'phase', fill: colour, r: o.fontSize * 0.4 }), values]
                : [Plot.barX(data, { x: 'ms', y: 'row', fy: 'phase', fill: colour, insetTop: 1, insetBottom: 1 }), Plot.ruleX([0]), values];
        if (!o.print) {
            marks.push(Plot.tip(data, Plot.pointerY({ x: 'ms', y: 'row', fy: 'phase', title: (d: PhaseDatum) => `${d.name}\n${formatNs(d.total_ns)}` })));
        }
        const svg = Plot.plot({
            width: o.width,
            height: top + phases.length * (rows.length * barHeight + o.fontSize) + o.fontSize * 3,
            marginTop: top,
            marginLeft,
            marginRight: o.fontSize * 6,
            marginBottom: o.fontSize * 3,
            style: plotStyle(o),
            x:
                scale === 'log'
                    ? { type: 'log', label: 'Time (ms, log scale)', grid: true, ...axis }
                    : { label: 'Time (ms)', grid: true, ...axis },
            y: { axis: null, domain: rows.map((r) => r.id) },
            fy: { domain: phases, label: null, axis: 'left', padding: 0.15 },
            marks,
        }) as SVGSVGElement;
        appendLegend(svg, entries, o);
        return svg;
    };
}
