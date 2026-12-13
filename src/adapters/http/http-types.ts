/** Transport-neutral request/response so routes can be exercised without opening a socket. */
export interface HttpRequest {
  readonly method: string;
  readonly path: string;
  readonly query: URLSearchParams;
  readonly headers: Readonly<Record<string, string | undefined>>;
  readonly body: string;
  /**
   * Peer address of the connection (e.g. `127.0.0.1`, `::1`, `::ffff:127.0.0.1`), when the
   * transport knows it. Absent means unknown and is never treated as loopback.
   */
  readonly remoteAddress?: string;
}

export interface HttpResponse {
  readonly status: number;
  readonly headers: Readonly<Record<string, string>>;
  readonly body: string;
}

export type RouteParams = Readonly<Record<string, string>>;

export type RouteHandler = (req: HttpRequest, params: RouteParams) => Promise<HttpResponse>;
