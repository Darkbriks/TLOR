import type { Value } from './model.ts';

export interface IndicatorInfo {
    label: string;
    unit: string;
    scale: number;
    decimals: number;
    lowerIsBetter: boolean;
}

const info = (label: string, unit: string, scale: number, decimals: number, lowerIsBetter = true): IndicatorInfo => ({
    label,
    unit,
    scale,
    decimals,
    lowerIsBetter,
});

export const INDICATORS: Readonly<Record<string, IndicatorInfo>> = {
    distance_m: info('Distance', 'km', 1 / 1000, 1),
    travel_s: info('Travel time', 'h', 1 / 3600, 1),
    service_s: info('Service time', 'h', 1 / 3600, 1),
    work_s: info('Work time', 'h', 1 / 3600, 1),
    overtime_s: info('Overtime', 'h', 1 / 3600, 2),
    routes: info('Routes', '', 1, 0),
    trucks_used: info('Truck-days used', '', 1, 0),
    collections: info('Collections', '', 1, 0, false),
    collected_kg: info('Collected', 't', 1 / 1000, 1, false),
    overflow_point_days: info('Overflow', 'point-days', 1, 0),
    overflow_kg_days: info('Overflow', 'kg·days', 1, 1),
    low_fill_collections: info('Low-fill collections', '', 1, 0),
    mean_fill_at_collection: info('Mean fill at collection', '%', 100, 1, false),
    workload_imbalance_s: info('Workload imbalance', 'h', 1 / 3600, 2),
    final_kg: info('Left at the end', 't', 1 / 1000, 1),
};

export const INDICATOR_NAMES: readonly string[] = Object.keys(INDICATORS);

export function indicatorInfo(name: string): IndicatorInfo | undefined {
    return Object.hasOwn(INDICATORS, name) ? INDICATORS[name] : undefined;
}

export function formatIndicator(name: string, value: number | null | undefined): string {
    if (value === null || value === undefined) return '';
    const known = indicatorInfo(name);
    return known ? (value * known.scale).toFixed(known.decimals) : String(value);
}

export function indicatorHeader(name: string): string {
    const known = indicatorInfo(name);
    if (!known) return name;
    return known.unit ? `${known.label} (${known.unit})` : known.label;
}

export function formatNs(ns: number): string {
    return ns < 1e9 ? `${(ns / 1e6).toFixed(2)} ms` : `${(ns / 1e9).toFixed(2)} s`;
}

export function formatValue(value: Value | undefined): string {
    return value === null || value === undefined ? '' : String(value);
}
