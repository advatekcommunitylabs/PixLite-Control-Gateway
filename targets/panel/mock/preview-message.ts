import type { Surface } from './types.ts';

type PreviewEnvelope = { version: 1; id: string; surface: Surface };
export type PreviewMessage = PreviewEnvelope & (
  { type: 'hello' | 'ping' } | { type: 'profile' | 'runtime'; value: unknown }
);

// Preserve the existing serialized-character limit. This is not a memory cap.
const MAX_STATE_LENGTH = 3_000_000;

/** Validate the local channel envelope; adapters still validate state contents. */
export function parsePreviewMessage(input: unknown, ownId: string): PreviewMessage | null {
  if (!input || typeof input !== 'object' || Array.isArray(input)) return null;
  const message = input as Record<string, unknown>;
  if (message.version !== 1 || typeof message.id !== 'string' || !message.id || message.id === ownId ||
      (message.surface !== 'web' && message.surface !== 'simulator')) return null;
  const envelope: PreviewEnvelope = { version: 1, id: message.id, surface: message.surface };
  if (message.type === 'hello' || message.type === 'ping') return { ...envelope, type: message.type };
  if (message.type !== 'profile' && message.type !== 'runtime') return null;
  // BroadcastChannel accepts cyclic values and bigint; JSON snapshots do not.
  // Missing values, serialization errors and oversized states must stay local.
  try {
    const serialized = JSON.stringify(message.value);
    if (typeof serialized !== 'string' || serialized.length > MAX_STATE_LENGTH) return null;
  } catch {
    return null;
  }
  return { ...envelope, type: message.type, value: message.value };
}
