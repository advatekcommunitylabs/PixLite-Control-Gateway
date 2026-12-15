// Every installed fixture intercepts all requests before navigation. This does
// not bind a port or start a server. Loopback avoids WebKit's synthetic .invalid
// fetch/cancellation error, reproduced independently with a caught fetch.
export const installedFixtureOrigin = 'http://127.0.0.1:18791';
