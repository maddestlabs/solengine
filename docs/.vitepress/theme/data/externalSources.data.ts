import fs from 'node:fs'
import path from 'node:path'
import { fileURLToPath } from 'node:url'
import { defineLoader } from 'vitepress'

export interface EngineEntry {
  name?: string
  url?: string
}

export interface ExternalSourceItem {
  label: string
  url: string
  kind?: 'encyclopedia' | 'rules' | 'archive' | 'paper'
}

export interface ExternalSourceRecord {
  name: string
  wikipedia_url?: string | null
  other_engines?: Record<string, EngineEntry>
  references?: string[]
  external_sources?: ExternalSourceItem[]
}

declare const data: Record<string, ExternalSourceRecord>
export { data }

export default defineLoader({
  watch: ['../../../games/catalog.json'],
  load(): Record<string, ExternalSourceRecord> {
    const here = path.dirname(fileURLToPath(import.meta.url))
    const catalogPath = path.resolve(here, '../../../games/catalog.json')
    const raw = JSON.parse(fs.readFileSync(catalogPath, 'utf-8')) as { games: any[] }

    const map: Record<string, ExternalSourceRecord> = {}
    for (const g of raw.games) {
      const hasWiki = Boolean(g.wikipedia_url)
      const hasEngines = Boolean(g.other_engines && Object.keys(g.other_engines).length > 0)
      const hasRefs = Array.isArray(g.references) && g.references.length > 0
      const hasExt = Array.isArray(g.external_sources) && g.external_sources.length > 0
      if (!hasWiki && !hasEngines && !hasRefs && !hasExt) continue

      const rec: ExternalSourceRecord = { name: g.name }
      if (hasWiki) rec.wikipedia_url = g.wikipedia_url
      if (hasEngines) rec.other_engines = g.other_engines
      if (hasRefs) rec.references = g.references
      if (hasExt) rec.external_sources = g.external_sources
      map[g.id] = rec
    }
    return map
  }
})
