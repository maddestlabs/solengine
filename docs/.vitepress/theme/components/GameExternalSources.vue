<script setup lang="ts">
import { computed } from 'vue'
import { useData, withBase } from 'vitepress'
import catalog from '../../../games/catalog.json'

interface EngineEntry {
  name?: string
  url?: string
}

interface ExternalSourceItem {
  label: string
  url: string
  kind?: 'encyclopedia' | 'rules' | 'archive' | 'paper'
}

interface CatalogGameRecord {
  id: string
  name: string
  wikipedia_url?: string | null
  other_engines?: Record<string, EngineEntry>
  references?: string[]
  external_sources?: ExternalSourceItem[]
}

const ENGINE_LABELS: Record<string, string> = {
  pretty_good_solitaire: 'Pretty Good Solitaire',
  solitaire_forever_2: 'Solitaire Forever II',
  bvs_solitaire: 'BVS Solitaire',
  pysolfc: 'PySolFC',
  parlett: 'Parlett Games',
  politaire: 'Politaire',
}

const EXCLUDED_ENGINES = new Set(['solsuite'])

const REFERENCE_LINKS: Record<string, { label: string; url: string; external: boolean }> = {
  Cadogan1870: {
    label: 'Lady Cadogan (1870) · Gutenberg',
    url: 'https://www.gutenberg.org/ebooks/21642',
    external: true,
  },
  Dick1883: {
    label: "Dick's Games of Patience (1883) · Archive",
    url: 'https://archive.org/search?query=%22Dick%27s+Games+of+Patience%22',
    external: true,
  },
  Jones1888: {
    label: 'Whitmore Jones (1888) · Archive',
    url: 'https://archive.org/details/gamesofpatiencef00joneiala',
    external: true,
  },
  MoreheadMottSmith1949: {
    label: 'Morehead & Mott-Smith (1949) · Archive',
    url: 'https://archive.org/details/completebookofso0000na',
    external: true,
  },
  ParlettSite: {
    label: 'David Parlett · Patience Archive',
    url: 'https://www.parlettgames.uk/patience/',
    external: true,
  },
  KellerSolLab: {
    label: 'Solitaire Laboratory',
    url: 'https://www.solitairelaboratory.com/',
    external: true,
  },
  KellerWorstSolitaire: {
    label: 'Keller · Auld Lang Syne Study',
    url: 'https://www.solitairelaboratory.com/worstsolitaire.html',
    external: true,
  },
  KellerFreeCell: {
    label: 'Keller · FreeCell FAQ',
    url: 'https://www.solitairelaboratory.com/fcfaq.html',
    external: true,
  },
  BlakeGent2019: {
    label: 'Blake & Gent (2019) · arXiv',
    url: 'https://arxiv.org/abs/1906.12314',
    external: true,
  },
}

const catalogById = new Map<string, CatalogGameRecord>()
for (const g of (catalog as { games: CatalogGameRecord[] }).games) {
  catalogById.set(g.id, g)
}

const { frontmatter } = useData()

const gameIds = computed<string[]>(() => {
  const raw = frontmatter.value?.id
  if (Array.isArray(raw)) {
    return raw.filter((v): v is string => typeof v === 'string' && v.trim().length > 0)
  }
  if (typeof raw === 'string' && raw.trim().length > 0) {
    return [raw.trim()]
  }
  return []
})

interface ResolvedLink {
  label: string
  url: string
  external: boolean
  tag: string
}

const links = computed<ResolvedLink[]>(() => {
  if (gameIds.value.length === 0) return []
  const seenUrls = new Set<string>()
  const out: ResolvedLink[] = []

  const add = (label: string, url: string, external: boolean, tag: string) => {
    if (!url || seenUrls.has(url)) return
    seenUrls.add(url)
    out.push({ label, url, external, tag })
  }

  for (const id of gameIds.value) {
    const rec = catalogById.get(id)
    if (!rec) continue

    if (rec.wikipedia_url) {
      add('Wikipedia', rec.wikipedia_url, true, 'Encyclopedia')
    }

    if (rec.other_engines) {
      for (const [key, entry] of Object.entries(rec.other_engines)) {
        if (EXCLUDED_ENGINES.has(key)) continue
        if (entry?.url) {
          const base = ENGINE_LABELS[key] || key
          const label = entry.name && entry.name.toLowerCase() !== rec.name.toLowerCase()
            ? `${base} (${entry.name})`
            : base
          add(label, entry.url, true, 'Rules')
        }
      }
    }

    if (Array.isArray(rec.external_sources)) {
      for (const src of rec.external_sources) {
        if (src?.label && src?.url) {
          add(src.label, src.url, true, 'Source')
        }
      }
    }

    if (Array.isArray(rec.references)) {
      for (const refKey of rec.references) {
        const mapped = REFERENCE_LINKS[refKey]
        if (mapped) {
          add(mapped.label, mapped.url, mapped.external, 'Primary')
        }
      }
    }
  }

  return out
})

const bibliographyUrl = computed(() => withBase('/games/REFERENCES'))
</script>

<template>
  <aside v-if="links.length > 0" class="sol-ext-sources" aria-label="External Rules and Primary Sources">
    <div class="sol-ext-header">
      <span class="sol-ext-title">External Rules &amp; Primary Sources</span>
      <a :href="bibliographyUrl" class="sol-ext-bib">Full Bibliography →</a>
    </div>
    <div class="sol-ext-pills">
      <a
        v-for="item in links"
        :key="item.url"
        :href="item.url"
        :target="item.external ? '_blank' : undefined"
        :rel="item.external ? 'noreferrer noopener' : undefined"
        class="sol-ext-pill"
      >
        <span class="sol-ext-tag">{{ item.tag }}</span>
        <span class="sol-ext-label">{{ item.label }}</span>
        <span v-if="item.external" class="sol-ext-arrow" aria-hidden="true">↗</span>
      </a>
    </div>
  </aside>
</template>

<style scoped>
.sol-ext-sources {
  margin: 1.75rem 0 1.25rem;
  padding: 0.9rem 1rem;
  border-radius: 10px;
  border: 1px solid var(--sol-card-border, var(--vp-c-divider));
  background: var(--sol-card-bg, var(--vp-c-bg-soft));
}

.sol-ext-header {
  display: flex;
  align-items: center;
  justify-content: space-between;
  gap: 8px;
  margin-bottom: 0.65rem;
}

.sol-ext-title {
  font-size: 0.72rem;
  font-weight: 700;
  text-transform: uppercase;
  letter-spacing: 0.08em;
  color: var(--sol-brass-bright, var(--vp-c-brand-1));
}

.sol-ext-bib {
  font-size: 0.75rem;
  color: var(--vp-c-text-2);
  text-decoration: none;
}

.sol-ext-bib:hover {
  color: var(--vp-c-brand-1);
}

.sol-ext-pills {
  display: flex;
  flex-wrap: wrap;
  gap: 0.45rem;
}

.sol-ext-pill {
  display: inline-flex;
  align-items: center;
  gap: 0.4rem;
  padding: 0.3rem 0.62rem;
  border-radius: 7px;
  font-size: 0.78rem;
  font-weight: 500;
  color: var(--vp-c-text-1);
  background: var(--vp-c-bg);
  border: 1px solid var(--vp-c-divider);
  text-decoration: none;
  transition: border-color 0.14s ease, background 0.14s ease;
}

.sol-ext-pill:hover {
  border-color: var(--sol-brass-mid, var(--vp-c-brand-1));
  background: rgba(198, 154, 71, 0.09);
}

.sol-ext-tag {
  font-size: 0.66rem;
  font-weight: 700;
  text-transform: uppercase;
  letter-spacing: 0.04em;
  color: var(--vp-c-text-3);
}

.sol-ext-arrow {
  font-size: 0.74rem;
  color: var(--vp-c-text-3);
}
</style>
