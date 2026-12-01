import * as Plot from '@observablehq/plot';
import { indicatorHeader, indicatorInfo } from '../labels.ts';
import type { Row } from '../model.ts';
import { composeSvg, plotStyle, seriesColour, svgText, textWidth, type Figure } from './common.ts';
import { appendLegend, legendHeight } from './legend.ts';

interface Bar {
    row: string;
    name: string;
    value: number;
}

export function indicatorsFigure(rows: Row[], slots: ReadonlyMap<string, number>, names: string[]): Figure {
    return (o) => {
        const entries = rows.map((r) => ({ label: r.name, colour: seriesColour(slots, r.id, o) }));
        const top = legendHeight(entries, o) + o.fontSize * 0.5;
        const columns = Math.max(1, Math.min(4, Math.floor(o.width / (o.fontSize * 16))));
        const panelWidth = o.width / columns;
        const panelHeight = o.fontSize * 11;
        const panels = names.map((name, i) => {
            const scale = indicatorInfo(name)?.scale ?? 1;
            const bars: Bar[] = rows.flatMap((r) => {
                const v = r.call?.indicators?.[name];
                return typeof v === 'number' ? [{ row: r.id, name: r.name, value: v * scale }] : [];
            });
            const values = bars.map((b) => b.value);
            const low = Math.min(0, ...values);
            const high = Math.max(0, ...values);
            const marks: Plot.Markish[] = [
                Plot.barY(bars, { x: 'row', y: 'value', fill: (b: Bar) => seriesColour(slots, b.row, o) }),
                Plot.ruleY([0]),
            ];
            if (!o.print) {
                marks.push(Plot.tip(bars, Plot.pointerX({ x: 'row', y: 'value', title: (b: Bar) => `${b.name}\n${b.value}` })));
            }
            const svg = Plot.plot({
                width: panelWidth,
                height: panelHeight,
                marginTop: o.fontSize * 2,
                marginLeft: o.fontSize * 4,
                marginRight: o.fontSize,
                marginBottom: o.fontSize,
                style: plotStyle(o),
                x: { axis: null, domain: rows.map((r) => r.id), padding: 0.2 },
                y: { domain: high > low ? [low, high] : [low, low + 1], nice: true, grid: true, label: null, ticks: 4 },
                marks,
            }) as SVGSVGElement;
            const header = indicatorHeader(name);
            const fitted = textWidth(header, o) > panelWidth ? `${header.slice(0, Math.floor(panelWidth / (0.55 * o.fontSize)) - 1)}…` : header;
            svg.append(svgText(o.fontSize * 0.5, o.fontSize * 1.1, fitted, o));
            return { svg, x: (i % columns) * panelWidth, y: top + Math.floor(i / columns) * panelHeight };
        });
        const height = top + Math.ceil(names.length / columns) * panelHeight;
        const root = composeSvg(o.width, height, panels);
        root.setAttribute('font-size', String(o.fontSize));
        root.setAttribute('fill', o.print ? 'black' : 'currentColor');
        appendLegend(root, entries, o);
        return root;
    };
}
