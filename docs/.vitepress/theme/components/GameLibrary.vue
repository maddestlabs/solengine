<script setup lang="ts">
import { computed, onBeforeUnmount, onMounted, ref, watch } from 'vue'
import { withBase } from 'vitepress'
import { data as games, type SlimCatalogGame as CatalogGame } from '../data/gameCatalog.data'
import inventorsData from '../../../games/inventors.json'
import GameLayoutIcon from './GameLayoutIcon.vue'

interface InventorRecord {
  id: string
  name: string
  sort_name?: string
  is_special?: boolean
}

const REPO_BLOB = 'https://github.com/maddestlabs/solengine/blob/main/'

const naturalCollator = new Intl.Collator(undefined, { numeric: true, sensitivity: 'base' })

const inventorMap = new Map<string, InventorRecord>()
for (const inv of inventorsData.inventors as InventorRecord[]) {
  inventorMap.set(inv.id, inv)
}

function getInventorName(slug: string): string {
  return inventorMap.get(slug)?.name ?? slug
}

function getInventorSortKey(g: CatalogGame): string {
  const first = (g.inventors && g.inventors.length ? g.inventors[0] : 'traditional')
  const rec = inventorMap.get(first)
  return rec?.sort_name ?? rec?.name ?? 'zzzz_Traditional'
}

const PAGE_SIZE = 48

const searchQuery = ref('')
const debouncedSearch = ref('')
let searchTimer: ReturnType<typeof setTimeout> | null = null

watch(searchQuery, (val) => {
  if (searchTimer) clearTimeout(searchTimer)
  if (!val.trim()) {
    debouncedSearch.value = ''
    return
  }
  searchTimer = setTimeout(() => {
    debouncedSearch.value = val
  }, 120)
})

const selectedFamily = ref('ALL')
const selectedInventor = ref('ALL')
const selectedSkill = ref<number | 'ALL'>('ALL')
const selectedMechanic = ref('ALL')
const selectedVisibility = ref('ALL')
const selectedDecks = ref<number | 'ALL'>('ALL')
const onlyDocumented = ref(false)
const sortBy = ref<
  | 'popularity_desc'
  | 'name_asc'
  | 'name_desc'
  | 'skill_desc'
  | 'skill_asc'
  | 'inventor_asc'
  | 'family'
  | 'decks_asc'
  | 'decks_desc'
  | 'docs_first'
>('popularity_desc')

const skillLabels: Record<number, string> = {
  1: 'Pure Luck',
  2: 'Mostly Luck',
  3: 'Balanced',
  4: 'Mostly Skill',
  5: 'Pure Skill'
}
const skillLevels = [1, 2, 3, 4, 5]

const families = computed(() => {
  const counts = new Map<string, number>()
  for (const g of games) {
    counts.set(g.family, (counts.get(g.family) ?? 0) + 1)
  }
  return Array.from(counts.entries())
    .sort((a, b) => a[0].localeCompare(b[0]))
    .map(([name, count]) => ({ name, count }))
})

const inventorOptions = computed(() => {
  const counts = new Map<string, number>()
  for (const g of games) {
    for (const slug of g.inventors && g.inventors.length ? g.inventors : ['traditional']) {
      counts.set(slug, (counts.get(slug) ?? 0) + 1)
    }
  }
  return Array.from(counts.entries())
    .map(([id, count]) => {
      const rec = inventorMap.get(id)
      return {
        id,
        name: rec?.name ?? id,
        sortName: rec?.sort_name ?? rec?.name ?? id,
        isSpecial: Boolean(rec?.is_special),
        count
      }
    })
    .sort((a, b) => {
      if (a.isSpecial !== b.isSpecial) return a.isSpecial ? 1 : -1
      return naturalCollator.compare(a.sortName, b.sortName)
    })
})

const namedInventorCount = computed(
  () => inventorOptions.value.filter((inv) => !inv.isSpecial).length
)

const mechanicLabels: Record<string, string> = {
  building: 'Building',
  sequence: 'Sequence',
  pairing: 'Pairing',
  clearing: 'Clearing',
  matching: 'Matching',
  grid_scoring: 'Grid Scoring',
  rpg: 'Roguelike RPG',
  sandbox: 'Sandbox'
}

const visibilityLabels: Record<string, string> = {
  open: 'Open',
  half_open: 'Half-Open',
  closed: 'Closed',
  hidden: 'Closed'
}

const mechanics = computed(() => {
  const present = new Set(games.map((g) => g.mechanic))
  return ['building', 'clearing', 'sequence', 'matching', 'pairing', 'grid_scoring', 'rpg', 'sandbox'].filter((m) =>
    present.has(m)
  )
})
const visibilities = ['open', 'half_open', 'closed']
const deckOptions = computed(() => {
  const present = new Set(games.map((g) => g.decks))
  return [1, 2, 3, 4].filter((d) => present.has(d))
})

const totalDocumented = computed(() => games.filter((g) => Boolean(g.solengine.doc)).length)

const hasActiveFilters = computed(
  () =>
    searchQuery.value.trim() !== '' ||
    selectedFamily.value !== 'ALL' ||
    selectedInventor.value !== 'ALL' ||
    selectedSkill.value !== 'ALL' ||
    selectedMechanic.value !== 'ALL' ||
    selectedVisibility.value !== 'ALL' ||
    selectedDecks.value !== 'ALL' ||
    onlyDocumented.value
)

function normalizeVisibility(v: string): string {
  return v === 'hidden' ? 'closed' : v
}

function searchTier(g: CatalogGame, q: string): number {
  const lowName = g.name.toLowerCase()
  if (lowName === q) return 0
  if (lowName.startsWith(q)) return 1
  if (lowName.includes(q)) return 2
  if ((g.aliases || []).some((a) => a.toLowerCase().includes(q))) return 2
  if ((g.inventors || []).some((s) => getInventorName(s).toLowerCase().includes(q))) return 2
  if (g.family.toLowerCase().includes(q) || g.id.toLowerCase().includes(q)) return 3
  return 4
}

const filteredGames = computed(() => {
  const q = debouncedSearch.value.trim().toLowerCase()
  const matched = games.filter((g) => {
    if (selectedFamily.value !== 'ALL' && g.family !== selectedFamily.value) return false
    if (selectedInventor.value !== 'ALL') {
      const invs = g.inventors && g.inventors.length ? g.inventors : ['traditional']
      if (!invs.includes(selectedInventor.value)) return false
    }
    if (selectedSkill.value !== 'ALL' && (g.skill_level ?? 3) !== selectedSkill.value) return false
    if (selectedMechanic.value !== 'ALL' && g.mechanic !== selectedMechanic.value) return false
    if (selectedVisibility.value !== 'ALL' && normalizeVisibility(g.visibility) !== selectedVisibility.value) return false
    if (selectedDecks.value !== 'ALL' && g.decks !== selectedDecks.value) return false
    if (onlyDocumented.value && !g.solengine.doc) return false

    if (q) {
      const invNames = (g.inventors || []).map(getInventorName)
      const haystack = [g.name, g.id, g.family, ...(g.aliases || []), ...invNames].join(' ').toLowerCase()
      if (!haystack.includes(q)) return false
    }
    return true
  })

  return matched.slice().sort((a, b) => {
    if (q) {
      const ta = searchTier(a, q)
      const tb = searchTier(b, q)
      if (ta !== tb) return ta - tb
    }
    switch (sortBy.value) {
      case 'popularity_desc': {
        const pa = a.popularity ?? 30
        const pb = b.popularity ?? 30
        if (pa !== pb) return pb - pa
        return naturalCollator.compare(a.name, b.name)
      }
      case 'name_asc':
        return naturalCollator.compare(a.name, b.name)
      case 'name_desc':
        return naturalCollator.compare(b.name, a.name)
      case 'skill_desc': {
        const sa = a.skill_level ?? 3
        const sb = b.skill_level ?? 3
        if (sa !== sb) return sb - sa
        return (b.popularity ?? 30) - (a.popularity ?? 30) || naturalCollator.compare(a.name, b.name)
      }
      case 'skill_asc': {
        const sa = a.skill_level ?? 3
        const sb = b.skill_level ?? 3
        if (sa !== sb) return sa - sb
        return (b.popularity ?? 30) - (a.popularity ?? 30) || naturalCollator.compare(a.name, b.name)
      }
      case 'inventor_asc': {
        const ic = naturalCollator.compare(getInventorSortKey(a), getInventorSortKey(b))
        if (ic !== 0) return ic
        return naturalCollator.compare(a.name, b.name)
      }
      case 'family': {
        const fc = naturalCollator.compare(a.family, b.family)
        if (fc !== 0) return fc
        return naturalCollator.compare(a.name, b.name)
      }
      case 'decks_asc':
        if (a.decks !== b.decks) return a.decks - b.decks
        return naturalCollator.compare(a.name, b.name)
      case 'decks_desc':
        if (a.decks !== b.decks) return b.decks - a.decks
        return naturalCollator.compare(a.name, b.name)
      case 'docs_first': {
        const ad = a.solengine.doc ? 0 : 1
        const bd = b.solengine.doc ? 0 : 1
        if (ad !== bd) return ad - bd
        return naturalCollator.compare(a.name, b.name)
      }
    }
  })
})

const visibleCount = ref(PAGE_SIZE)
const visibleGames = computed(() => filteredGames.value.slice(0, visibleCount.value))
const remainingCount = computed(() => Math.max(0, filteredGames.value.length - visibleCount.value))
const loadMoreSentinel = ref<HTMLElement | null>(null)
let loadObserver: IntersectionObserver | null = null

watch(filteredGames, () => {
  visibleCount.value = PAGE_SIZE
})

function loadMore() {
  if (visibleCount.value < filteredGames.value.length) {
    visibleCount.value = Math.min(filteredGames.value.length, visibleCount.value + PAGE_SIZE)
  }
}

function showAll() {
  visibleCount.value = filteredGames.value.length
}

function setupObserver() {
  loadObserver?.disconnect()
  loadObserver = null
  if (typeof IntersectionObserver === 'undefined' || !loadMoreSentinel.value) return
  loadObserver = new IntersectionObserver(
    (entries) => {
      if (entries.some((e) => e.isIntersecting)) {
        loadMore()
      }
    },
    { rootMargin: '400px 0px' }
  )
  loadObserver.observe(loadMoreSentinel.value)
}

onMounted(setupObserver)
watch(loadMoreSentinel, setupObserver)

onBeforeUnmount(() => {
  if (searchTimer) clearTimeout(searchTimer)
  loadObserver?.disconnect()
  loadObserver = null
})

function resetFilters() {
  if (searchTimer) clearTimeout(searchTimer)
  searchQuery.value = ''
  debouncedSearch.value = ''
  selectedFamily.value = 'ALL'
  selectedInventor.value = 'ALL'
  selectedSkill.value = 'ALL'
  selectedMechanic.value = 'ALL'
  selectedVisibility.value = 'ALL'
  selectedDecks.value = 'ALL'
  onlyDocumented.value = false
}

function inventorUrl(slug: string): string {
  return withBase('/games/inventors/' + slug)
}

function docUrl(docPath: string | null): string | null {
  if (!docPath) return null
  return withBase('/games/' + docPath.replace(/\.md$/, ''))
}

function eatscriptUrl(relPath: string | null): string | null {
  if (!relPath) return null
  return REPO_BLOB + relPath
}
</script>

<template>
  <div class="sol-library">
    <!-- Top Stats & Search Chassis -->
    <div class="sol-chassis">
      <div class="sol-chassis-header">
        <div class="sol-stats">
          <span class="sol-stat-pill"><strong>{{ games.length }}</strong> Playable Games</span>
          <span class="sol-stat-pill"><strong>{{ families.length }}</strong> Families</span>
          <a :href="withBase('/games/inventors/')" class="sol-stat-pill sol-stat-link">
            <strong>{{ namedInventorCount }}</strong> Inventors ↗
          </a>
          <span class="sol-stat-pill sol-stat-brass"><strong>{{ totalDocumented }}</strong> Deep Specs</span>
        </div>
        <div class="sol-results-count">
          Showing <strong>{{ filteredGames.length }}</strong> of {{ games.length }}
        </div>
      </div>

      <div class="sol-controls-row">
        <input
          v-model="searchQuery"
          type="search"
          class="sol-search-input"
          placeholder="Search games, inventors (e.g. Parlett), historical aliases, or IDs..."
          aria-label="Search SolEngine games"
        />

        <select v-model="selectedFamily" class="sol-select" aria-label="Filter by family">
          <option value="ALL">All Families ({{ families.length }})</option>
          <option v-for="fam in families" :key="fam.name" :value="fam.name">
            {{ fam.name }} ({{ fam.count }})
          </option>
        </select>

        <select v-model="selectedInventor" class="sol-select" aria-label="Filter by inventor">
          <option value="ALL">All Inventors ({{ inventorOptions.length }})</option>
          <option v-for="inv in inventorOptions" :key="inv.id" :value="inv.id">
            {{ inv.name }} ({{ inv.count }})
          </option>
        </select>

        <select v-model="sortBy" class="sol-select" aria-label="Sort games">
          <option value="popularity_desc">Sort: Popularity</option>
          <option value="name_asc">Sort: Name (A–Z)</option>
          <option value="name_desc">Sort: Name (Z–A)</option>
          <option value="skill_desc">Sort: Skill (Highest First)</option>
          <option value="skill_asc">Sort: Skill (Luck First)</option>
          <option value="inventor_asc">Sort: Inventor (A–Z)</option>
          <option value="family">Sort: Family (A–Z)</option>
          <option value="decks_asc">Sort: Decks (Fewest)</option>
          <option value="decks_desc">Sort: Decks (Most)</option>
          <option value="docs_first">Sort: Full Spec First</option>
        </select>

        <button
          v-if="hasActiveFilters"
          type="button"
          class="sol-reset-btn"
          @click="resetFilters"
        >
          Reset
        </button>
      </div>

      <div class="sol-filter-groups">
        <div class="sol-filter-group">
          <span class="sol-filter-label">Mechanic</span>
          <div class="sol-chip-row">
            <button
              type="button"
              class="sol-chip"
              :class="{ active: selectedMechanic === 'ALL' }"
              @click="selectedMechanic = 'ALL'"
            >
              All
            </button>
            <button
              v-for="m in mechanics"
              :key="m"
              type="button"
              class="sol-chip"
              :class="{ active: selectedMechanic === m }"
              @click="selectedMechanic = selectedMechanic === m ? 'ALL' : m"
            >
              {{ mechanicLabels[m] || m }}
            </button>
          </div>
        </div>

        <div class="sol-filter-group">
          <span class="sol-filter-label">Skill Level</span>
          <div class="sol-chip-row">
            <button
              type="button"
              class="sol-chip"
              :class="{ active: selectedSkill === 'ALL' }"
              @click="selectedSkill = 'ALL'"
            >
              All
            </button>
            <button
              v-for="s in skillLevels"
              :key="s"
              type="button"
              class="sol-chip"
              :class="{ active: selectedSkill === s }"
              @click="selectedSkill = selectedSkill === s ? 'ALL' : s"
            >
              {{ skillLabels[s] }}
            </button>
          </div>
        </div>

        <div class="sol-filter-inline">
          <div class="sol-filter-group">
            <span class="sol-filter-label">Visibility</span>
            <div class="sol-chip-row">
              <button
                type="button"
                class="sol-chip"
                :class="{ active: selectedVisibility === 'ALL' }"
                @click="selectedVisibility = 'ALL'"
              >
                All
              </button>
              <button
                v-for="v in visibilities"
                :key="v"
                type="button"
                class="sol-chip"
                :class="{ active: selectedVisibility === v }"
                @click="selectedVisibility = selectedVisibility === v ? 'ALL' : v"
              >
                {{ visibilityLabels[v] || v }}
              </button>
            </div>
          </div>

          <div class="sol-filter-group">
            <span class="sol-filter-label">Decks</span>
            <div class="sol-chip-row">
              <button
                type="button"
                class="sol-chip"
                :class="{ active: selectedDecks === 'ALL' }"
                @click="selectedDecks = 'ALL'"
              >
                All
              </button>
              <button
                v-for="d in deckOptions"
                :key="d"
                type="button"
                class="sol-chip"
                :class="{ active: selectedDecks === d }"
                @click="selectedDecks = selectedDecks === d ? 'ALL' : d"
              >
                {{ d }} {{ d === 1 ? 'Deck' : 'Decks' }}
              </button>
            </div>
          </div>

          <div class="sol-filter-group">
            <span class="sol-filter-label">Docs</span>
            <div class="sol-chip-row">
              <button
                type="button"
                class="sol-chip"
                :class="{ active: onlyDocumented }"
                @click="onlyDocumented = !onlyDocumented"
              >
                Full Spec Only
              </button>
            </div>
          </div>
        </div>
      </div>
    </div>

    <!-- Empty State -->
    <div v-if="filteredGames.length === 0" class="sol-empty">
      <p>No solitaire games match the current filters.</p>
      <button type="button" class="sol-reset-btn" @click="resetFilters">Clear all filters</button>
    </div>

    <!-- Game Cards Grid -->
    <template v-else>
      <div class="sol-grid">
        <article
          v-for="game in visibleGames"
          :key="game.id"
          class="sol-card"
          :class="{ 'is-documented': Boolean(game.solengine.doc) }"
        >
        <div class="sol-card-top">
          <GameLayoutIcon :game-id="game.id" size="md" class="sol-card-icon" />
          <div class="sol-card-heading">
            <div class="sol-card-meta-row">
              <div class="sol-card-family">{{ game.family }}</div>
              <span
                class="sol-status-badge"
                :class="game.solengine.doc ? 'status-doc' : 'status-impl'"
              >
                {{ game.solengine.doc ? 'Full Spec' : 'Playable' }}
              </span>
            </div>
            <h3 class="sol-card-title">
              <a v-if="game.solengine.doc" :href="docUrl(game.solengine.doc)!" class="sol-title-link">
                {{ game.name }}
              </a>
              <span v-else>{{ game.name }}</span>
            </h3>
          </div>
        </div>

        <div v-if="game.inventors && game.inventors.length" class="sol-inventor-row">
          <span class="sol-aliases-label">by</span>
          <template v-for="(slug, idx) in game.inventors" :key="slug">
            <a :href="inventorUrl(slug)" class="sol-inventor-link">{{ getInventorName(slug) }}</a>
            <span v-if="idx < game.inventors.length - 1">, </span>
          </template>
        </div>

        <div v-if="game.aliases && game.aliases.length" class="sol-aliases">
          <span class="sol-aliases-label">aka:</span>
          {{ game.aliases.slice(0, 3).join(' · ') }}
        </div>

        <div class="sol-meta-tags">
          <span class="sol-meta-tag sol-meta-skill" :class="`skill-${game.skill_level ?? 3}`">
            {{ skillLabels[game.skill_level ?? 3] }}
          </span>
          <span class="sol-meta-tag">{{ game.decks }} {{ game.decks === 1 ? 'Deck' : 'Decks' }}</span>
          <span class="sol-meta-tag">{{ visibilityLabels[game.visibility] || game.visibility }}</span>
          <span class="sol-meta-tag">{{ mechanicLabels[game.mechanic] || game.mechanic }}</span>
        </div>

        <div class="sol-card-actions">
          <a
            :href="game.solengine.play_url"
            target="_blank"
            rel="noreferrer"
            class="sol-btn sol-btn-play"
          >
            Play ↗
          </a>
          <a
            v-if="game.solengine.doc"
            :href="docUrl(game.solengine.doc)!"
            class="sol-btn sol-btn-spec"
          >
            Read Spec
          </a>
          <a
            v-if="game.solengine.eatscript"
            :href="eatscriptUrl(game.solengine.eatscript)!"
            target="_blank"
            rel="noreferrer"
            class="sol-btn sol-btn-code"
            :title="`View ${game.solengine.eatscript} on GitHub`"
          >
            .eats
          </a>
        </div>
      </article>
      </div>

      <div v-if="remainingCount > 0" ref="loadMoreSentinel" class="sol-load-more">
        <span class="sol-load-more-status">
          Showing {{ visibleGames.length }} of {{ filteredGames.length }}
        </span>
        <div class="sol-load-more-actions">
          <button type="button" class="sol-load-more-btn" @click="loadMore">
            Load {{ Math.min(PAGE_SIZE, remainingCount) }} More
          </button>
          <button type="button" class="sol-load-more-all" @click="showAll">
            Show All ({{ remainingCount }} remaining)
          </button>
        </div>
      </div>
    </template>
  </div>
</template>

<style scoped>
.sol-library {
  margin-top: 1.25rem;
}

.sol-chassis {
  background: var(--sol-card-bg);
  border: 1px solid var(--sol-card-border);
  border-radius: 12px;
  padding: 1.15rem 1.25rem;
  box-shadow:
    0 10px 28px rgba(0, 0, 0, 0.22),
    inset 0 1px 0 rgba(240, 204, 92, 0.12);
  margin-bottom: 1.5rem;
}

.sol-chassis-header {
  display: flex;
  flex-wrap: wrap;
  justify-content: space-between;
  align-items: center;
  gap: 0.75rem;
  margin-bottom: 0.9rem;
}

.sol-stats {
  display: flex;
  flex-wrap: wrap;
  gap: 0.5rem;
}

.sol-stat-pill {
  font-size: 0.8rem;
  padding: 0.22rem 0.65rem;
  border-radius: 999px;
  background: var(--vp-c-bg-soft);
  border: 1px solid var(--vp-c-divider);
  color: var(--vp-c-text-2);
}

.sol-stat-pill strong {
  color: var(--vp-c-text-1);
}

.sol-stat-brass {
  border-color: var(--sol-brass-mid);
  background: var(--vp-c-brand-soft);
  color: var(--vp-c-brand-1);
}

.sol-stat-brass strong {
  color: var(--vp-c-brand-1);
}

.sol-results-count {
  font-size: 0.84rem;
  color: var(--vp-c-text-2);
}

.sol-controls-row {
  display: flex;
  flex-wrap: wrap;
  gap: 0.65rem;
  margin-bottom: 0.95rem;
}

.sol-search-input {
  flex: 1 1 280px;
  padding: 0.58rem 0.85rem;
  border-radius: 8px;
  border: 1px solid var(--vp-c-border);
  background: var(--vp-c-bg);
  color: var(--vp-c-text-1);
  font-size: 0.92rem;
  outline: none;
  transition: border-color 0.15s ease;
}

.sol-search-input:focus {
  border-color: var(--sol-brass-bright);
}

.sol-select {
  flex: 0 1 220px;
  padding: 0.58rem 0.75rem;
  border-radius: 8px;
  border: 1px solid var(--vp-c-border);
  background: var(--vp-c-bg);
  color: var(--vp-c-text-1);
  font-size: 0.88rem;
  cursor: pointer;
}

.sol-reset-btn {
  padding: 0.5rem 0.9rem;
  border-radius: 8px;
  border: 1px solid var(--sol-copper);
  background: transparent;
  color: var(--sol-copper);
  font-size: 0.84rem;
  font-weight: 600;
  cursor: pointer;
  transition: background-color 0.15s ease;
}

.sol-reset-btn:hover {
  background: rgba(224, 138, 87, 0.12);
}

.sol-filter-groups {
  display: flex;
  flex-direction: column;
  gap: 0.65rem;
}

.sol-filter-inline {
  display: flex;
  flex-wrap: wrap;
  gap: 0.75rem 1.5rem;
}

.sol-filter-group {
  display: flex;
  flex-wrap: wrap;
  align-items: center;
  gap: 0.45rem;
}

.sol-filter-label {
  font-size: 0.72rem;
  font-weight: 700;
  text-transform: uppercase;
  letter-spacing: 0.08em;
  color: var(--vp-c-text-3);
  margin-right: 0.2rem;
}

.sol-chip-row {
  display: flex;
  flex-wrap: wrap;
  gap: 0.35rem;
}

.sol-chip {
  font-size: 0.78rem;
  font-weight: 500;
  padding: 0.24rem 0.62rem;
  border-radius: 6px;
  border: 1px solid var(--vp-c-divider);
  background: var(--vp-c-bg);
  color: var(--vp-c-text-2);
  cursor: pointer;
  transition: all 0.15s ease;
}

.sol-chip:hover {
  border-color: var(--sol-brass-mid);
  color: var(--vp-c-text-1);
}

.sol-chip.active {
  background: var(--vp-c-brand-soft);
  border-color: var(--sol-brass-bright);
  color: var(--vp-c-brand-1);
  font-weight: 600;
}

.sol-grid {
  display: grid;
  grid-template-columns: repeat(auto-fill, minmax(275px, 1fr));
  gap: 1rem;
}

.sol-card {
  display: flex;
  flex-direction: column;
  background: var(--sol-card-bg);
  border: 1px solid var(--vp-c-divider);
  border-radius: 10px;
  padding: 1rem 1.05rem;
  content-visibility: auto;
  contain-intrinsic-size: 275px 210px;
  transition: border-color 0.18s ease, transform 0.18s ease, box-shadow 0.18s ease;
}

.sol-card.is-documented {
  border-color: var(--sol-card-border);
  box-shadow: inset 0 1px 0 rgba(240, 204, 92, 0.1);
}

.sol-card:hover {
  border-color: var(--sol-brass-mid);
  transform: translateY(-2px);
  box-shadow: 0 8px 20px rgba(0, 0, 0, 0.22);
}

.sol-card:hover .sol-card-icon {
  --sol-lay-border: var(--sol-brass-bright);
  filter: brightness(1.06);
}

.sol-card-top {
  display: flex;
  align-items: flex-start;
  gap: 0.72rem;
}

.sol-card-heading {
  flex: 1;
  min-width: 0;
}

.sol-card-meta-row {
  display: flex;
  justify-content: space-between;
  align-items: center;
  gap: 0.4rem;
  margin-bottom: 0.18rem;
}

.sol-card-family {
  font-size: 0.7rem;
  font-weight: 700;
  text-transform: uppercase;
  letter-spacing: 0.09em;
  color: var(--sol-brass-mid);
  overflow: hidden;
  text-overflow: ellipsis;
  white-space: nowrap;
}

.sol-card-title {
  margin: 0 !important;
  padding: 0 !important;
  border: none !important;
  font-family: var(--sol-font-display);
  font-size: 1.05rem !important;
  line-height: 1.3 !important;
  color: var(--vp-c-text-1);
}

.sol-title-link {
  color: inherit !important;
  text-decoration: none !important;
}

.sol-title-link:hover {
  color: var(--vp-c-brand-1) !important;
}

.sol-status-badge {
  flex-shrink: 0;
  font-size: 0.68rem;
  font-weight: 700;
  text-transform: uppercase;
  letter-spacing: 0.05em;
  padding: 0.18rem 0.5rem;
  border-radius: 999px;
}

.status-doc {
  background: var(--vp-c-brand-soft);
  color: var(--vp-c-brand-1);
  border: 1px solid rgba(240, 204, 92, 0.35);
}

.status-impl {
  background: var(--vp-c-bg-soft);
  color: var(--vp-c-text-3);
  border: 1px solid var(--vp-c-divider);
}

.sol-aliases {
  margin-top: 0.45rem;
  font-size: 0.78rem;
  color: var(--vp-c-text-2);
  line-height: 1.4;
}

.sol-aliases-label {
  color: var(--vp-c-text-3);
  font-style: italic;
}

.sol-meta-tags {
  display: flex;
  flex-wrap: wrap;
  gap: 0.35rem;
  margin-top: 0.75rem;
  margin-bottom: 0.95rem;
}

.sol-meta-tag {
  font-size: 0.72rem;
  padding: 0.15rem 0.48rem;
  border-radius: 4px;
  background: var(--vp-c-bg-soft);
  color: var(--vp-c-text-2);
}

.sol-card-actions {
  margin-top: auto;
  display: flex;
  gap: 0.45rem;
  align-items: center;
}

.sol-btn {
  display: inline-flex;
  align-items: center;
  justify-content: center;
  font-size: 0.79rem;
  font-weight: 600;
  padding: 0.38rem 0.72rem;
  border-radius: 6px;
  text-decoration: none !important;
  transition: all 0.15s ease;
}

.sol-btn-play {
  background: linear-gradient(180deg, var(--sol-brass-bright) 0%, var(--sol-brass-mid) 100%);
  color: #16110b !important;
  border: 1px solid var(--sol-brass-mid);
  box-shadow: inset 0 1px 0 rgba(255, 250, 224, 0.4);
}

.sol-btn-play:hover {
  filter: brightness(1.08);
}

.sol-btn-spec {
  background: var(--vp-c-bg-soft);
  color: var(--vp-c-text-1) !important;
  border: 1px solid var(--vp-c-border);
}

.sol-btn-spec:hover {
  border-color: var(--sol-brass-bright);
  color: var(--vp-c-brand-1) !important;
}

.sol-btn-code {
  margin-left: auto;
  font-family: var(--vp-font-family-mono);
  font-size: 0.72rem;
  color: var(--vp-c-text-3) !important;
  border: 1px solid transparent;
  padding: 0.34rem 0.48rem;
}

.sol-btn-code:hover {
  color: var(--vp-c-brand-1) !important;
  border-color: var(--vp-c-divider);
}

.sol-empty {
  text-align: center;
  padding: 2.5rem 1rem;
  border: 1px dashed var(--vp-c-border);
  border-radius: 10px;
  color: var(--vp-c-text-2);
}

.sol-stat-link {
  text-decoration: none;
  color: inherit;
  transition: border-color 0.15s ease;
}

.sol-stat-link:hover {
  border-color: var(--vp-c-brand-1);
}

.sol-inventor-row {
  font-size: 0.8rem;
  color: var(--vp-c-text-2);
}

.sol-inventor-link {
  color: var(--vp-c-brand-1);
  text-decoration: none;
  font-weight: 500;
}

.sol-inventor-link:hover {
  text-decoration: underline;
}

.sol-meta-skill {
  border-color: rgba(212, 168, 67, 0.35);
}

.sol-load-more {
  margin-top: 1.5rem;
  padding: 1rem 1.25rem;
  display: flex;
  flex-wrap: wrap;
  align-items: center;
  justify-content: space-between;
  gap: 0.75rem;
  border-radius: 10px;
  border: 1px solid var(--vp-c-divider);
  background: var(--sol-card-bg);
}

.sol-load-more-status {
  font-size: 0.85rem;
  color: var(--vp-c-text-2);
}

.sol-load-more-actions {
  display: flex;
  flex-wrap: wrap;
  gap: 0.5rem;
}

.sol-load-more-btn {
  padding: 0.45rem 0.95rem;
  border-radius: 8px;
  border: 1px solid var(--sol-brass-mid);
  background: var(--vp-c-brand-soft);
  color: var(--vp-c-brand-1);
  font-size: 0.84rem;
  font-weight: 600;
  cursor: pointer;
  transition: filter 0.15s ease, border-color 0.15s ease;
}

.sol-load-more-btn:hover {
  border-color: var(--sol-brass-bright);
  filter: brightness(1.08);
}

.sol-load-more-all {
  padding: 0.45rem 0.85rem;
  border-radius: 8px;
  border: 1px solid var(--vp-c-divider);
  background: transparent;
  color: var(--vp-c-text-2);
  font-size: 0.82rem;
  font-weight: 500;
  cursor: pointer;
  transition: border-color 0.15s ease, color 0.15s ease;
}

.sol-load-more-all:hover {
  border-color: var(--sol-brass-mid);
  color: var(--vp-c-text-1);
}
</style>
