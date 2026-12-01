export type Value = number | string | boolean | null;

export interface PhaseNode {
    name: string;
    count: number;
    total_ns: number;
    min_ns: number;
    max_ns: number;
    counters: Record<string, number>;
    children: PhaseNode[];
}

export interface Call {
    step: string;
    method: string;
    params: Record<string, Value>;
    seed: Value;
    instance: Record<string, number>;
    status: string;
    wall_ns: number;
    phases: PhaseNode[];
    counters: Record<string, number>;
    indicators: Record<string, number | null> | null;
}

export interface Context {
    library_version?: string;
    git_commit?: string;
    build_type?: string;
    compiler?: string;
    os?: string;
    started_at?: string;
    user: Record<string, Value>;
}

export interface Report {
    path: string;
    context: Context;
    phases: PhaseNode[];
    counters: Record<string, number>;
    calls: Call[];
}

export interface RouteStat {
    date: string;
    route: number;
    truck: number;
    distance: number;
    duration: number;
    load_kg: number;
    points: number;
}

export interface ScheduleEntry {
    date: string;
    point_id: number;
    collected_kg: number;
    fill_rate: number;
}

export interface Solution {
    routes: Map<string, number[][]>;
    routeStats: RouteStat[] | null;
    schedule: ScheduleEntry[] | null;
}

export interface Row {
    id: string;
    name: string;
    dir: string;
    report: Report | null;
    callIndex: number | null;
    call: Call | null;
    solution: Solution | null;
}

export interface InputFile {
    path: string;
    text: string;
    batch?: number;
}

export interface Loaded {
    rows: Row[];
    notices: string[];
}
