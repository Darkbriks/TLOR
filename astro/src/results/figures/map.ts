import * as Plot from '@observablehq/plot';
import type { MapPoint, Road } from '../mapdata.ts';
import { routeSegments, type Segment } from '../mapview.ts';
import type { RouteStat, ScheduleEntry } from '../model.ts';
import {
    composeSvg,
    fillStops,
    GREY,
    idlePointColour,
    isDarkTheme,
    mixRamp,
    PALETTE,
    PALETTE_DARK,
    plotStyle,
    svgText,
    type Figure,
    type FigureOptions,
} from './common.ts';
import { appendLegend, appendRamp, legendHeight, rampHeight } from './legend.ts';

export interface MapPanel {
    name: string;
    routes: number[][];
    collected: ScheduleEntry[];
    stats: RouteStat[];
}

export interface MapInput {
    points: MapPoint[];
    roads: Road[];
    panels: MapPanel[];
}

const MAX_ROUTE_COLOURS = 8;

function routeColour(route: number, o: FigureOptions): string {
    if (route >= MAX_ROUTE_COLOURS) return GREY;
    return (!o.print && isDarkTheme() ? PALETTE_DARK : PALETTE)[route];
}

const darkScreen = (o: FigureOptions) => !o.print && isDarkTheme();
const fillColour = (rate: number, o: FigureOptions) => mixRamp(rate, fillStops(darkScreen(o)));

function roadFeatures(roads: Road[], major: boolean) {
    return roads
        .filter((r) => r.major === major)
        .map((r) => ({ type: 'Feature' as const, properties: {}, geometry: { type: 'LineString' as const, coordinates: r.coords } }));
}

function panelSvg(input: MapInput, panel: MapPanel, o: FigureOptions, width: number): SVGSVGElement {
    const byId = new Map(input.points.map((p) => [p.id, p]));
    const { segments } = routeSegments(panel.routes, byId);
    const shown = input.points.filter((p) => p.active || p.depot);
    const collected = panel.collected.flatMap((e) => {
        const p = byId.get(e.point_id);
        return p ? [{ ...p, kg: e.collected_kg, fill: e.fill_rate }] : [];
    });
    const collectedIds = new Set(collected.map((p) => p.id));
    const idle = shown.filter((p) => p.active && !collectedIds.has(p.id));
    const depot = shown.filter((p) => p.depot);
    const ink = o.print ? 'black' : 'currentColor';
    const surface = o.print ? 'white' : 'var(--sl-color-bg, white)';
    const marks: Plot.Markish[] = [
        Plot.geo(roadFeatures(input.roads, false), { stroke: o.print ? '#d8d7d0' : 'var(--sl-color-gray-5, #d8d7d0)', strokeWidth: 0.4 }),
        Plot.geo(roadFeatures(input.roads, true), { stroke: o.print ? '#b5b4ab' : 'var(--sl-color-gray-4, #b5b4ab)', strokeWidth: 1 }),
        Plot.dot(idle, { x: 'lon', y: 'lat', r: 1.5, fill: idlePointColour(darkScreen(o)) }),
        Plot.arrow(segments, {
            x1: (s: Segment) => s.from.lon,
            y1: (s: Segment) => s.from.lat,
            x2: (s: Segment) => s.to.lon,
            y2: (s: Segment) => s.to.lat,
            stroke: (s: Segment) => routeColour(s.route, o),
            strokeWidth: 1.5,
            headLength: o.fontSize * 0.7,
            insetEnd: 4.5,
            insetStart: 2,
        }),
        Plot.dot(collected, { x: 'lon', y: 'lat', r: 3.5, fill: (p: { fill: number }) => fillColour(p.fill, o), stroke: surface, strokeWidth: 0.75 }),
        Plot.dot(depot, { x: 'lon', y: 'lat', r: 5, symbol: 'square', fill: ink, stroke: surface }),
    ];
    if (!o.print) {
        const routeTips = panel.routes.flatMap((route, index) => {
            const mid = segments.filter((s) => s.route === index)[Math.floor(segments.filter((s) => s.route === index).length / 2)];
            const stat = panel.stats.find((s) => s.route === index);
            if (!mid) return [];
            const detail = stat
                ? `\n${(stat.distance / 1000).toFixed(1)} km, ${(stat.duration / 3600).toFixed(2)} h\n${stat.load_kg.toFixed(0)} kg, ${stat.points} points, truck ${stat.truck}`
                : '';
            return [{ lon: (mid.from.lon + mid.to.lon) / 2, lat: (mid.from.lat + mid.to.lat) / 2, title: `Route ${index + 1} (${route.length - 2} stops)${detail}` }];
        });
        const pointTips = collected.map((p) => ({ lon: p.lon, lat: p.lat, title: `${p.id} ${p.label}\n${p.kg.toFixed(1)} kg, ${(p.fill * 100).toFixed(1)} % full` }));
        marks.push(Plot.tip([...pointTips, ...routeTips], Plot.pointer({ x: 'lon', y: 'lat', title: 'title' })));
    }
    return Plot.plot({
        width,
        projection: {
            type: 'mercator',
            domain: { type: 'MultiPoint', coordinates: shown.map((p) => [p.lon, p.lat]) },
            inset: o.fontSize,
        },
        marginTop: input.panels.length > 1 ? o.fontSize * 1.8 : 0,
        style: plotStyle(o),
        marks,
    }) as SVGSVGElement;
}

export function mapFigure(input: MapInput): Figure {
    return (o) => {
        const routeCount = Math.max(0, ...input.panels.map((p) => p.routes.length));
        const entries = Array.from({ length: Math.min(routeCount, MAX_ROUTE_COLOURS) }, (_, i) => ({ label: `Route ${i + 1}`, colour: routeColour(i, o) }));
        if (routeCount > MAX_ROUTE_COLOURS) entries.push({ label: `Routes ${MAX_ROUTE_COLOURS + 1}+`, colour: GREY });
        const legendWidth = o.width * 0.6;
        const top = Math.max(legendHeight(entries, o, legendWidth), rampHeight(o)) + o.fontSize * 0.5;
        const gap = input.panels.length > 1 ? o.fontSize : 0;
        const panelWidth = (o.width - gap * (input.panels.length - 1)) / input.panels.length;
        const svgs = input.panels.map((panel) => {
            const svg = panelSvg(input, panel, o, panelWidth);
            if (input.panels.length > 1) svg.append(svgText(o.fontSize * 0.5, o.fontSize * 1.2, panel.name, o));
            return svg;
        });
        const height = top + Math.max(...svgs.map((s) => Number(s.getAttribute('height'))));
        const root = composeSvg(
            o.width,
            height,
            svgs.map((svg, i) => ({ svg, x: i * (panelWidth + gap), y: top })),
        );
        root.setAttribute('font-size', String(o.fontSize));
        root.setAttribute('fill', o.print ? 'black' : 'currentColor');
        appendLegend(root, entries, o, legendWidth);
        appendRamp(root, { domain: [0, 100], colour: (t) => fillColour(t, o), label: 'Fill at collection (%)' }, o);
        return root;
    };
}
