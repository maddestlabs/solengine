<script setup lang="ts">
import { computed } from 'vue'
import { useData, withBase } from 'vitepress'
import { data as catalogGames, type SlimCatalogGame } from '../data/gameCatalog.data'
import GameLayoutIcon from './GameLayoutIcon.vue'

const { frontmatter } = useData()

const currentIds = computed<Set<string>>(() => {
  const raw = frontmatter.value?.id
  const set = new Set<string>()
  if (Array.isArray(raw)) {
    for (const v of raw) {
      if (typeof v === 'string' && v.trim()) set.add(v.trim().toLowerCase())
    }
  } else if (typeof raw === 'string' && raw.trim()) {
    set.add(raw.trim().toLowerCase())
  }
  return set
})

const ancestorIds = computed<Set<string>>(() => {
  const raw = frontmatter.value?.ancestor
  const set = new Set<string>()
  if (Array.isArray(raw)) {
    for (const v of raw) {
      if (typeof v === 'string' && v.trim()) set.add(v.trim().toLowerCase())
    }
  } else if (typeof raw === 'string' && raw.trim()) {
    set.add(raw.trim().toLowerCase())
  }
  return set
})

interface RelatedCard {
  id: string
  name: string
  url: string
  badge: string
  family: string
}

function docUrl(docPath: string): string {
  return withBase('/games/' + docPath.replace(/\.md$/, ''))
}

const relatedGames = computed<RelatedCard[]>(() => {
  if (currentIds.value.size === 0) return []

  const currentRecords = catalogGames.filter((g) => currentIds.value.has(g.id.toLowerCase()))
  const primary: SlimCatalogGame | undefined = currentRecords[0]
  const currentDocUrls = new Set(
    currentRecords.map((g) => g.solengine.doc).filter((d): d is string => Boolean(d))
  )

  const targetFamily = (
    (typeof frontmatter.value?.family === 'string' ? frontmatter.value.family : '') ||
    primary?.family ||
    ''
  ).toLowerCase()
  const targetMechanic = (
    (typeof frontmatter.value?.mechanic === 'string' ? frontmatter.value.mechanic : '') ||
    primary?.mechanic ||
    ''
  ).toLowerCase()
  const targetVisibility = (
    (typeof frontmatter.value?.info_type === 'string' ? frontmatter.value.info_type : '') ||
    primary?.visibility ||
    ''
  ).toLowerCase()
  const targetDecks =
    typeof frontmatter.value?.decks === 'number'
      ? frontmatter.value.decks
      : (primary?.decks ?? 1)

  const scored: { game: SlimCatalogGame; score: number; badge: string }[] = []

  for (const g of catalogGames) {
    if (!g.solengine.doc) continue
    const gid = g.id.toLowerCase()
    if (currentIds.value.has(gid)) continue
    if (currentDocUrls.has(g.solengine.doc)) continue

    let score = 0
    let badge = g.family || `${g.decks}D`

    const isAncestor = ancestorIds.value.has(gid)
    const gFam = (g.family || '').toLowerCase()
    const sameFamily = Boolean(targetFamily && gFam === targetFamily)

    if (isAncestor) {
      score += 200
      badge = 'Ancestor'
    }
    if (sameFamily) {
      score += 100
      if (g.name.toLowerCase() === targetFamily) score += 14
      if (!isAncestor) badge = 'Same Family'
    }
    if (targetMechanic && (g.mechanic || '').toLowerCase() === targetMechanic) {
      score += 16
    }
    if (g.decks === targetDecks) {
      score += 6
    }
    if (targetVisibility && (g.visibility || '').toLowerCase() === targetVisibility) {
      score += 4
    }

    if (score >= 16) {
      scored.push({ game: g, score, badge })
    }
  }

  scored.sort((a, b) => {
    if (b.score !== a.score) return b.score - a.score
    const popDiff = (b.game.popularity ?? 35) - (a.game.popularity ?? 35)
    if (popDiff !== 0) return popDiff
    return a.game.name.localeCompare(b.game.name)
  })

  const seenDocs = new Set<string>()
  const out: RelatedCard[] = []
  for (const item of scored) {
    const doc = item.game.solengine.doc!
    if (seenDocs.has(doc)) continue
    seenDocs.add(doc)
    out.push({
      id: item.game.id,
      name: item.game.name,
      url: docUrl(doc),
      badge: item.badge,
      family: item.game.family || ''
    })
    if (out.length >= 6) break
  }
  return out
})

const libraryUrl = computed(() => withBase('/games/'))
</script>

<template>
  <aside
    v-if="relatedGames.length > 0"
    class="sol-related-games"
    aria-label="Related solitaire games"
  >
    <div class="sol-related-header">
      <span class="sol-related-title">Related Games</span>
      <a :href="libraryUrl" class="sol-related-all">Browse All Games →</a>
    </div>
    <div class="sol-related-grid">
      <a
        v-for="item in relatedGames"
        :key="item.id"
        :href="item.url"
        class="sol-related-card"
      >
        <GameLayoutIcon :gameId="item.id" size="sm" />
        <span class="sol-related-meta">
          <span class="sol-related-name">{{ item.name }}</span>
          <span class="sol-related-badge">{{ item.badge }}</span>
        </span>
      </a>
    </div>
  </aside>
</template>

<style scoped>
.sol-related-games {
  margin: 1.75rem 0 1rem;
  padding: 0.9rem 1rem;
  border-radius: 10px;
  border: 1px solid var(--sol-card-border, var(--vp-c-divider));
  background: var(--sol-card-bg, var(--vp-c-bg-soft));
}

.sol-related-header {
  display: flex;
  align-items: center;
  justify-content: space-between;
  gap: 8px;
  margin-bottom: 0.7rem;
}

.sol-related-title {
  font-size: 0.72rem;
  font-weight: 700;
  text-transform: uppercase;
  letter-spacing: 0.08em;
  color: var(--sol-brass-bright, var(--vp-c-brand-1));
}

.sol-related-all {
  font-size: 0.75rem;
  color: var(--vp-c-text-2);
  text-decoration: none;
}

.sol-related-all:hover {
  color: var(--vp-c-brand-1);
}

.sol-related-grid {
  display: grid;
  grid-template-columns: repeat(auto-fill, minmax(185px, 1fr));
  gap: 0.5rem;
}

.sol-related-card {
  display: flex;
  align-items: center;
  gap: 0.55rem;
  padding: 0.42rem 0.6rem;
  border-radius: 8px;
  background: var(--vp-c-bg);
  border: 1px solid var(--vp-c-divider);
  text-decoration: none;
  color: var(--vp-c-text-1);
  transition: border-color 0.14s ease, background 0.14s ease, transform 0.14s ease;
}

.sol-related-card:hover {
  border-color: var(--sol-brass-mid, var(--vp-c-brand-1));
  background: rgba(198, 154, 71, 0.09);
  transform: translateY(-1px);
}

.sol-related-meta {
  display: flex;
  flex-direction: column;
  min-width: 0;
  gap: 1px;
}

.sol-related-name {
  font-size: 0.82rem;
  font-weight: 600;
  line-height: 1.2;
  white-space: nowrap;
  overflow: hidden;
  text-overflow: ellipsis;
}

.sol-related-badge {
  font-size: 0.66rem;
  font-weight: 600;
  text-transform: uppercase;
  letter-spacing: 0.04em;
  color: var(--vp-c-text-3);
  white-space: nowrap;
  overflow: hidden;
  text-overflow: ellipsis;
}
</style>
