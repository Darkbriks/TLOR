import type { Call, Row, RouteStat, ScheduleEntry, Solution } from './model.ts';

export interface DailyPoint {
    date: string;
    distance_m: number | null;
    work_s: number | null;
    load_kg: number | null;
    routes: number | null;
    trucks: number | null;
    collections: number | null;
    mean_fill: number | null;
}

export type DailyKey = Exclude<keyof DailyPoint, 'date'>;

export const DAILY_QUANTITIES: readonly { key: DailyKey; label: string; unit: string; scale: number }[] = [
    { key: 'distance_m', label: 'Distance', unit: 'km', scale: 1 / 1000 },
    { key: 'work_s', label: 'Work time', unit: 'h', scale: 1 / 3600 },
    { key: 'load_kg', label: 'Load', unit: 't', scale: 1 / 1000 },
    { key: 'routes', label: 'Routes', unit: '', scale: 1 },
    { key: 'trucks', label: 'Trucks', unit: '', scale: 1 },
    { key: 'collections', label: 'Collections', unit: '', scale: 1 },
    { key: 'mean_fill', label: 'Mean fill', unit: '%', scale: 100 },
];

function groupByDate<T extends { date: string }>(items: T[] | null): Map<string, T[]> {
    const groups = new Map<string, T[]>();
    for (const item of items ?? []) {
        const group = groups.get(item.date);
        if (group) group.push(item);
        else groups.set(item.date, [item]);
    }
    return groups;
}

const sum = (values: number[]) => values.reduce((a, b) => a + b, 0);

export function dailySeries(solution: Solution): DailyPoint[] {
    const stats = groupByDate<RouteStat>(solution.routeStats);
    const schedule = groupByDate<ScheduleEntry>(solution.schedule);
    const dates =
        solution.routes.size > 0 ? [...solution.routes.keys()] : [...new Set([...stats.keys(), ...schedule.keys()])];
    return dates.sort().map((date) => {
        const day = stats.get(date) ?? [];
        const collected = schedule.get(date) ?? [];
        const hasStats = solution.routeStats !== null;
        const hasSchedule = solution.schedule !== null;
        return {
            date,
            distance_m: hasStats ? sum(day.map((s) => s.distance)) : null,
            work_s: hasStats ? sum(day.map((s) => s.duration)) : null,
            load_kg: hasStats ? sum(day.map((s) => s.load_kg)) : null,
            routes: solution.routes.size > 0 ? (solution.routes.get(date)?.length ?? 0) : hasStats ? day.length : null,
            trucks: hasStats ? new Set(day.map((s) => s.truck)).size : null,
            collections: hasSchedule ? collected.length : null,
            mean_fill: collected.length > 0 ? sum(collected.map((e) => e.fill_rate)) / collected.length : null,
        };
    });
}

export function truckWork(solution: Solution): { date: string; truck: number; work_s: number }[] {
    const work = new Map<string, { date: string; truck: number; work_s: number }>();
    for (const s of solution.routeStats ?? []) {
        const key = `${s.date}|${s.truck}`;
        const cell = work.get(key);
        if (cell) cell.work_s += s.duration;
        else work.set(key, { date: s.date, truck: s.truck, work_s: s.duration });
    }
    return [...work.values()].sort((a, b) => (a.date < b.date ? -1 : a.date > b.date ? 1 : a.truck - b.truck));
}

export function fillValues(solution: Solution): number[] {
    return (solution.schedule ?? []).map((e) => e.fill_rate);
}

export function lowFillThreshold(call: Call | null): number {
    const value = call?.params['evaluation.low_fill_threshold'];
    return typeof value === 'number' ? value : 0.5;
}

export function truckLabels(row: Row): string[] {
    const declared = row.call?.instance.trucks ?? row.call?.params['fleet.trucks'];
    const count = typeof declared === 'number' && declared > 0 ? declared : 0;
    const trucks = new Set(Array.from({ length: count }, (_, i) => i));
    for (const s of row.solution?.routeStats ?? []) trucks.add(s.truck);
    return [...trucks].sort((a, b) => a - b).map((t) => `Truck ${t}`);
}
