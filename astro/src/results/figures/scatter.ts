import * as Plot from '@observablehq/plot';
import { scatterData, type ScatterPoint } from '../compare.ts';
import { indicatorHeader, indicatorInfo } from '../labels.ts';
import type { Row } from '../model.ts';
import { BLUES, GREY, plotStyle, seriesColour, type Figure } from './common.ts';
import { appendLegend, appendRamp, legendHeight, rampHeight } from './legend.ts';

export function scatterFigure(
    rows: Row[],
    slots: ReadonlyMap<string, number>,
    x: string,
    y: string,
    colourBy: string | null,
): Figure {
    return (o) => {
        const sx = indicatorInfo(x)?.scale ?? 1;
        const sy = indicatorInfo(y)?.scale ?? 1;
        const points = scatterData(rows, x, y, colourBy).map((p) => ({ ...p, x: p.x * sx, y: p.y * sy }));
        const ticked = points.filter((p) => slots.has(p.id));
        const others = points.filter((p) => !slots.has(p.id));
        const cs = others.map((p) => p.c).filter((c): c is number => c !== null);
        const domain: [number, number] = cs.length > 0 ? [Math.min(...cs), Math.max(...cs)] : [0, 1];
        const ramp = Plot.scale({ color: { type: 'linear', domain: [0, 1], range: [BLUES[1], BLUES[6]] } });
        const rampColour = (t: number) => String(ramp.apply(t));
        const colourOfC = (c: number | null) =>
            c === null ? GREY : rampColour(domain[1] > domain[0] ? (c - domain[0]) / (domain[1] - domain[0]) : 0.5);
        const entries = ticked.map((p) => ({ label: p.name, colour: seriesColour(slots, p.id, o) }));
        const withRamp = colourBy !== null && cs.length > 0;
        const legendWidth = withRamp ? o.width * 0.6 : o.width;
        const top = Math.max(legendHeight(entries, o, legendWidth), withRamp ? rampHeight(o) : 0) + o.fontSize * 1.5;
        const marks: Plot.Markish[] = [
            Plot.dot(others, { x: 'x', y: 'y', r: 4, fill: (p: ScatterPoint) => colourOfC(p.c) }),
            Plot.dot(ticked, {
                x: 'x',
                y: 'y',
                r: 6,
                fill: (p: ScatterPoint) => seriesColour(slots, p.id, o),
                stroke: o.print ? 'white' : 'var(--sl-color-bg, white)',
                strokeWidth: 1.5,
            }),
            Plot.text(ticked, { x: 'x', y: 'y', text: 'name', dy: -o.fontSize, fill: o.print ? 'black' : 'currentColor' }),
        ];
        if (!o.print) {
            marks.push(
                Plot.tip(
                    points,
                    Plot.pointer({
                        x: 'x',
                        y: 'y',
                        title: (p: ScatterPoint) =>
                            `${p.name}\n${indicatorHeader(x)}: ${p.x}\n${indicatorHeader(y)}: ${p.y}${p.c === null ? '' : `\n${colourBy}: ${p.c}`}`,
                    }),
                ),
            );
        }
        const svg = Plot.plot({
            width: o.width,
            height: Math.min(o.width * 0.6, o.fontSize * 32) + top,
            marginTop: top,
            marginLeft: o.fontSize * 6,
            marginBottom: o.fontSize * 3.5,
            inset: o.fontSize,
            style: plotStyle(o),
            x: { label: indicatorHeader(x), grid: true, labelAnchor: 'center', labelArrow: 'none' },
            y: { label: indicatorHeader(y), grid: true, labelAnchor: 'center', labelArrow: 'none' },
            marks,
        }) as SVGSVGElement;
        appendLegend(svg, entries, o, legendWidth);
        if (withRamp) appendRamp(svg, { domain, colour: rampColour, label: colourBy }, o);
        return svg;
    };
}
