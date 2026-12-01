import { parseCollectionSchedule, parseRouteStatistics, parseRoutes } from './csv.ts';
import type { Call, InputFile, Loaded, Report, Row, Solution } from './model.ts';
import { LoadError, parseReport } from './report.ts';

const ROUTES = /^routes_(\d{4}-\d{2}-\d{2})\.json$/;
const SOLUTION_CSV = new Set(['route_statistics.csv', 'collection_schedule.csv']);

const byText = (a: string, b: string) => (a < b ? -1 : a > b ? 1 : 0);

function split(path: string): { dir: string; base: string } {
    const i = path.lastIndexOf('/');
    return { dir: i < 0 ? '' : path.slice(0, i), base: path.slice(i + 1) };
}

export function isCandidate(path: string): boolean {
    const parts = path.split('/');
    if (parts.some((p) => p === 'node_modules' || p === '.git')) return false;
    const base = parts[parts.length - 1];
    return base.endsWith('.json') || SOLUTION_CSV.has(base);
}

interface Group {
    dir: string;
    batch: number | undefined;
    reports: Report[];
    solution: Solution | null;
}

function baseName(report: Report | null, dir: string): string {
    const experiment = report?.context.user.experiment;
    if (typeof experiment === 'string' && experiment !== '') return experiment;
    if (dir !== '') return split(dir).base;
    return report ? split(report.path).base.replace(/\.json$/, '') : 'run';
}

function readFile(file: InputFile, group: Group): void {
    const { base } = split(file.path);
    const solution = () => (group.solution ??= { routes: new Map(), routeStats: null, schedule: null });
    const routes = ROUTES.exec(base);
    if (routes) {
        const parsed = parseRoutes(file.text, file.path);
        solution().routes.set(routes[1], parsed);
    } else if (base === 'route_statistics.csv') {
        const parsed = parseRouteStatistics(file.text, file.path);
        solution().routeStats = parsed;
    } else if (base === 'collection_schedule.csv') {
        const parsed = parseCollectionSchedule(file.text, file.path);
        solution().schedule = parsed;
    } else {
        const report = parseReport(file.text, file.path);
        if (report) group.reports.push(report);
    }
}

function attachment(group: Group): { target: Call | null; reason: string } {
    if (group.reports.length > 1) return { target: null, reason: `${group.reports.length} reports in the directory` };
    const withIndicators = group.reports[0].calls.filter((c) => c.indicators !== null);
    if (withIndicators.length === 1) return { target: withIndicators[0], reason: '' };
    return { target: null, reason: `the report has ${withIndicators.length} calls with indicators` };
}

function dedupe(rows: Row[]): void {
    const seen = new Map<string, number>();
    for (const row of rows) {
        const n = (seen.get(row.name) ?? 0) + 1;
        seen.set(row.name, n);
        if (n > 1) row.name = `${row.name} (${n})`;
    }
}

export function buildRows(files: InputFile[]): Loaded {
    const notices: string[] = [];
    const groups = new Map<string, Group>();
    for (const file of [...files].sort((a, b) => byText(a.path, b.path))) {
        if (!isCandidate(file.path)) continue;
        const { dir } = split(file.path);
        const key = `${file.batch ?? ''}|${dir}`;
        let group = groups.get(key);
        if (!group) {
            group = { dir, batch: file.batch, reports: [], solution: null };
            groups.set(key, group);
        }
        try {
            readFile(file, group);
        } catch (e) {
            if (!(e instanceof LoadError)) throw e;
            notices.push(e.message);
        }
    }
    const rows: Row[] = [];
    for (const key of [...groups.keys()].sort(byText)) {
        const group = groups.get(key)!;
        const { dir, reports, solution } = group;
        const prefix = group.batch === undefined ? '' : `${group.batch}:`;
        if (reports.length === 0) {
            if (solution) {
                rows.push({ id: `${prefix}${dir}/`, name: baseName(null, dir), dir, report: null, callIndex: null, call: null, solution });
            }
            continue;
        }
        const { target, reason } = attachment(group);
        if (solution && target === null) notices.push(`${dir || '.'}: solution files not attached (${reason})`);
        for (const report of reports) {
            report.calls.forEach((call, i) => {
                const base = baseName(report, dir);
                rows.push({
                    id: `${prefix}${report.path}#${i}`,
                    name: report.calls.length > 1 ? `${base} #${i} ${call.step}` : base,
                    dir,
                    report,
                    callIndex: i,
                    call,
                    solution: call === target ? solution : null,
                });
            });
        }
    }
    dedupe(rows);
    return { rows, notices };
}
