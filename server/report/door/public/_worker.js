// The address players' reports go to: it hands them on to the Worker, which has no address of its own.
export default { fetch: (request, env) => env.REPORTS.fetch(request) };
