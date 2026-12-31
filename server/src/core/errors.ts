// An answer that is not a success: a status and one word, which Hurbex turns into a text.
import type { ContentfulStatusCode } from 'hono/utils/http-status';

export class ApiError extends Error {
    readonly status: ContentfulStatusCode;
    constructor(status: ContentfulStatusCode, code: string) {
        super(code);
        this.status = status;
    }
}
