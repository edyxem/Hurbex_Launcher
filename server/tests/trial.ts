// "npm run trial": the server in front of the trial Supabase of this PC, to try two Hurbex together
// (docs/development.md). First: supabase/tests/run.ps1 -Serve 54400. Ctrl+C stops it.
import { startServer } from './start.ts';

const server = await startServer(54401, { url: 'http://127.0.0.1:54400', anonKey: 'trial', serverKey: 'trial-server-key' }, true);
console.log(`ready: ${server.url}`);
process.on('SIGINT', () => void server.stop().then(() => process.exit(0)));
