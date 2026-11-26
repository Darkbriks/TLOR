import * as Plot from '@observablehq/plot';
import { hierarchy, partition, type HierarchyRectangularNode } from 'd3-hierarchy';
import { formatNs } from '../labels.ts';
import type { Call, PhaseNode, Row } from '../model.ts';
import { selfNs, topLevelComparison } from '../phases.ts';
import { BLUES, plotStyle, seriesColour, textWidth, type Figure } from './common.ts';
import { appendLegend, legendHeight } from './legend.ts';

interface Cell {
    name: string;
    path: string;
    x1: number;
    x2: number;
    y1: number;
    y2: number;
    total_ns: number;
    share: number;
    fill: string;
    ink: string;
}

export function phaseIcicle(call: Call): Figure {
    return (o) => {
        const top: PhaseNode = {
            name: call.method || call.step,
            count: 1,
            total_ns: call.wall_ns,
            min_ns: call.wall_ns,
            max_ns: call.wall_ns,
            counters: {},
            children: call.phases,
        };
        const root = hierarchy(top, (d) => d.children).sum(selfNs);
        const depth = root.height + 1;
        const laid: HierarchyRectangularNode<PhaseNode> = partition<PhaseNode>().size([1, depth])(root);
        const totalMs = call.wall_ns / 1e6;
        const cells: Cell[] = laid.descendants().map((d) => {
            const step = Math.min(d.depth, BLUES.length - 1);
            return {
                name: d.data.name,
                path: d.ancestors().reverse().slice(1).map((a) => a.data.name).join('/') || d.data.name,
                x1: d.x0 * totalMs,
                x2: d.x1 * totalMs,
                y1: d.y0,
                y2: d.y1,
                total_ns: d.data.total_ns,
                share: d.parent ? d.data.total_ns / Math.max(1, d.parent.data.total_ns) : 1,
                fill: BLUES[step],
                ink: step < 3 ? '#0b0b0b' : '#ffffff',
            };
        });
        const labelled = cells.filter((c) => ((c.x2 - c.x1) / totalMs) * (o.width - o.fontSize * 3) > textWidth(c.name, o) + 8);
        const rowHeight = o.fontSize * 2.2;
        const marks: Plot.Markish[] = [
            Plot.rect(cells, { x1: 'x1', x2: 'x2', y1: 'y1', y2: 'y2', fill: 'fill', inset: 0.5 }),
            Plot.text(labelled, { x: (c: Cell) => (c.x1 + c.x2) / 2, y: (c: Cell) => (c.y1 + c.y2) / 2, text: 'name', fill: 'ink' }),
        ];
        if (!o.print) {
            marks.push(
                Plot.tip(
                    cells,
                    Plot.pointer({
                        x: (c: Cell) => (c.x1 + c.x2) / 2,
                        y: (c: Cell) => (c.y1 + c.y2) / 2,
                        title: (c: Cell) => `${c.path}\n${formatNs(c.total_ns)} (${(c.share * 100).toFixed(1)} % of parent)`,
                    }),
                ),
            );
        }
        return Plot.plot({
            width: o.width,
            height: depth * rowHeight + o.fontSize * 3.5,
            marginLeft: o.fontSize * 1.5,
            marginRight: o.fontSize * 1.5,
            marginTop: 2,
            marginBottom: o.fontSize * 3,
            style: plotStyle(o),
            x: { domain: [0, totalMs], label: 'Time (ms)', labelAnchor: 'center', labelArrow: 'none' },
            y: { domain: [depth, 0], axis: null },
            marks,
        }) as SVGSVGElement;
    };
}

export function phaseBars(rows: Row[], slots: ReadonlyMap<string, number>): Figure {
    return (o) => {
        const data = topLevelComparison(rows).map((e) => ({ ...e, ms: e.total_ns / 1e6 }));
        const phases = [...new Set(data.map((d) => d.phase))];
        const entries = rows.map((r) => ({ label: r.name, colour: seriesColour(slots, r.id, o) }));
        const top = legendHeight(entries, o) + o.fontSize;
        const barHeight = o.fontSize * 1.2;
        const marginLeft = Math.max(...phases.map((p) => textWidth(p, o))) + o.fontSize;
        const marks: Plot.Markish[] = [
            Plot.barX(data, {
                x: 'ms',
                y: 'row',
                fy: 'phase',
                fill: (d: { row: string }) => seriesColour(slots, d.row, o),
                insetTop: 1,
                insetBottom: 1,
            }),
            Plot.ruleX([0]),
        ];
        if (!o.print) {
            marks.push(Plot.tip(data, Plot.pointerY({ x: 'ms', y: 'row', fy: 'phase', title: (d: { name: string; total_ns: number }) => `${d.name}\n${formatNs(d.total_ns)}` })));
        }
        const svg = Plot.plot({
            width: o.width,
            height: top + phases.length * (rows.length * barHeight + o.fontSize) + o.fontSize * 3,
            marginTop: top,
            marginLeft,
            marginBottom: o.fontSize * 3,
            style: plotStyle(o),
            x: { label: 'Time (ms)', grid: true, labelAnchor: 'center', labelArrow: 'none' },
            y: { axis: null, domain: rows.map((r) => r.id) },
            fy: { domain: phases, label: null, axis: 'left', padding: 0.15 },
            marks,
        }) as SVGSVGElement;
        appendLegend(svg, entries, o);
        return svg;
    };
}
