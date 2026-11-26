import * as Plot from '@observablehq/plot';
import { DAILY_QUANTITIES, dailySeries, fillValues, lowFillThreshold, truckWork, type DailyKey } from '../daily.ts';
import type { Row } from '../model.ts';
import { plotStyle, rampColour, seriesColour, utcDay, type Figure } from './common.ts';
import { appendLegend, appendRamp, legendHeight, rampHeight } from './legend.ts';

interface DailyDatum {
    row: string;
    name: string;
    date: Date;
    value: number;
}

const axis = { labelAnchor: 'center', labelArrow: 'none' } as const;

export function dailyFigure(rows: Row[], slots: ReadonlyMap<string, number>, key: DailyKey): Figure {
    return (o) => {
        const quantity = DAILY_QUANTITIES.find((q) => q.key === key) ?? DAILY_QUANTITIES[0];
        const data: DailyDatum[] = rows.flatMap((r) => {
            const series = dailySeries(r.solution!);
            if (series.every((d) => d[key] === null && key !== 'mean_fill')) return [];
            return series.map((d) => ({
                row: r.id,
                name: r.name,
                date: utcDay(d.date),
                value: d[key] === null ? Number.NaN : d[key]! * quantity.scale,
            }));
        });
        const shown = rows.filter((r) => data.some((d) => d.row === r.id));
        const entries = shown.map((r) => ({ label: r.name, colour: seriesColour(slots, r.id, o) }));
        const top = legendHeight(entries, o) + o.fontSize;
        const marks: Plot.Markish[] = [
            Plot.ruleY([0]),
            Plot.lineY(data, { x: 'date', y: 'value', z: 'row', stroke: (d: DailyDatum) => seriesColour(slots, d.row, o), strokeWidth: 2 }),
        ];
        if (!o.print) {
            marks.push(
                Plot.tip(
                    data,
                    Plot.pointerX({
                        x: 'date',
                        y: 'value',
                        title: (d: DailyDatum) => `${d.name}\n${d.date.toISOString().slice(0, 10)}\n${Number(d.value.toFixed(2))}`,
                    }),
                ),
            );
        }
        const svg = Plot.plot({
            width: o.width,
            height: Math.min(o.width * 0.45, o.fontSize * 26) + top,
            marginTop: top,
            marginLeft: o.fontSize * 5,
            marginBottom: o.fontSize * 3.5,
            style: plotStyle(o),
            x: { type: 'utc', label: 'Date', ...axis },
            y: { label: quantity.unit ? `${quantity.label} (${quantity.unit})` : quantity.label, grid: true, zero: true, ...axis },
            marks,
        }) as SVGSVGElement;
        appendLegend(svg, entries, o);
        return svg;
    };
}

export function fillFigure(rows: Row[], slots: ReadonlyMap<string, number>): Figure {
    return (o) => {
        const data = rows.flatMap((r) => fillValues(r.solution!).map((v) => ({ name: r.name, row: r.id, fill: v * 100 })));
        const largest = Math.max(100, ...data.map((d) => d.fill));
        const end = Math.ceil(largest / 5) * 5;
        const thresholds = Array.from({ length: end / 5 + 1 }, (_, i) => i * 5);
        const rules = rows.map((r) => ({ name: r.name, x: lowFillThreshold(r.call) * 100 }));
        const marginLeft = o.fontSize * 5;
        const bins = {
            x: 'fill',
            fill: (d: { row: string }) => seriesColour(slots, d.row, o),
            thresholds,
            insetLeft: 0.5,
            insetRight: 0.5,
        };
        return Plot.plot({
            width: o.width,
            height: rows.length * o.fontSize * 9 + o.fontSize * 4,
            marginLeft,
            marginRight: o.fontSize * 8,
            marginBottom: o.fontSize * 3.5,
            style: plotStyle(o),
            x: { domain: [0, end], label: 'Fill rate at collection (%)', ...axis },
            y: { label: 'Collections', grid: true, ...axis },
            fy: { domain: rows.map((r) => r.name), label: null, axis: 'right' },
            marks: [
                Plot.rectY(data, { ...Plot.binX({ y: 'count' }, bins), fy: 'name' }),
                Plot.ruleY([0]),
                Plot.ruleX(rules, { x: 'x', fy: 'name', stroke: o.print ? 'black' : 'currentColor', strokeDasharray: '4,3' }),
            ],
        }) as SVGSVGElement;
    };
}

export function trucksFigure(row: Row): Figure {
    return (o) => {
        const dates = dailySeries(row.solution!).map((d) => d.date);
        const cells = truckWork(row.solution!).map((c) => ({ date: c.date, truck: `Truck ${c.truck}`, hours: c.work_s / 3600 }));
        const trucks = [...new Set(cells.map((c) => c.truck))].sort();
        const max = Math.max(1, ...cells.map((c) => c.hours));
        const top = rampHeight(o) + o.fontSize;
        const step = Math.max(1, Math.ceil(dates.length / Math.max(1, o.width / (o.fontSize * 7))));
        const marks: Plot.Markish[] = [
            Plot.cell(cells, { x: 'date', y: 'truck', fill: (c: { hours: number }) => rampColour(c.hours / max), inset: 0.5 }),
        ];
        if (!o.print) {
            marks.push(Plot.tip(cells, Plot.pointer({ x: 'date', y: 'truck', title: (c: { date: string; truck: string; hours: number }) => `${c.truck}, ${c.date}\n${c.hours.toFixed(2)} h` })));
        }
        const svg = Plot.plot({
            width: o.width,
            height: top + trucks.length * o.fontSize * 2 + o.fontSize * 4,
            marginTop: top,
            marginLeft: o.fontSize * 5,
            marginBottom: o.fontSize * 4,
            style: plotStyle(o),
            x: { type: 'band', domain: dates, ticks: dates.filter((_, i) => i % step === 0), label: 'Date', tickRotate: 0, ...axis },
            y: { domain: trucks, label: null },
            marks,
        }) as SVGSVGElement;
        appendRamp(svg, { domain: [0, max], colour: rampColour, label: 'Work (h)' }, o);
        return svg;
    };
}
