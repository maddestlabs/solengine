import fs from 'node:fs'
import path from 'node:path'
import { fileURLToPath } from 'node:url'
import { defineLoader } from 'vitepress'

export interface SlimCatalogGame {
  id: string
  name: string
  family: string
  decks: number
  mechanic: string
  visibility: string
  aliases: string[]
  inventors?: string[]
  skill_level?: number
  popularity?: number
  solengine: {
    status: string
    eatscript: string | null
    doc: string | null
    play_url: string
  }
}

declare const data: SlimCatalogGame[]
export { data }

const ACTIVE_STATUSES = new Set(['documented', 'implemented', 'solver-tuned'])

export default defineLoader({
  watch: ['../../../games/catalog.json'],
  load(): SlimCatalogGame[] {
    const here = path.dirname(fileURLToPath(import.meta.url))
    const catalogPath = path.resolve(here, '../../../games/catalog.json')
    const raw = JSON.parse(fs.readFileSync(catalogPath, 'utf-8')) as { games: any[] }

    const out: SlimCatalogGame[] = []
    for (const g of raw.games) {
      if (!ACTIVE_STATUSES.has(g.solengine?.status)) continue
      const entry: SlimCatalogGame = {
        id: g.id,
        name: g.name,
        family: g.family,
        decks: g.decks,
        mechanic: g.mechanic,
        visibility: g.visibility,
        aliases: Array.isArray(g.aliases) ? g.aliases : [],
        solengine: {
          status: g.solengine.status,
          eatscript: g.solengine.eatscript ?? null,
          doc: g.solengine.doc ?? null,
          play_url: g.solengine.play_url
        }
      }
      if (Array.isArray(g.inventors) && g.inventors.length) entry.inventors = g.inventors
      if (typeof g.skill_level === 'number') entry.skill_level = g.skill_level
      if (typeof g.popularity === 'number') entry.popularity = g.popularity
      out.push(entry)
    }
    return out
  }
})
