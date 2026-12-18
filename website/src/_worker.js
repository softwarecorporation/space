export default {
  fetch(request, env) {
    const { pathname } = new URL(request.url);
    // The Pages asset cache can still serve files removed from a deployment.
    if (pathname === "/shell.js" || /^\/(console|v86)(\/|$)/.test(pathname)) {
      return new Response(null, { status: 404, headers: { "Cache-Control": "no-store" } });
    }
    return env.ASSETS.fetch(request);
  },
};
