// Browser previews load each optional translation on demand. The installed
// build supplies the same functions from its single compressed catalog asset.
export const optionalCatalogs = {
  fr: async () => (await import('./locales/fr.ts')).default,
  es: async () => (await import('./locales/es.ts')).default,
};
