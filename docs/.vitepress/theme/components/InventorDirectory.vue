<script setup lang="ts">
import { computed } from 'vue'
import { withBase } from 'vitepress'
import catalog from '../../../games/catalog.json'
import inventorsData from '../../../games/inventors.json'

interface InventorRecord {
  id: string
  name: string
  sort_name?: string
  era?: string
  years?: string
  nationality?: string
  is_special?: boolean
  bio: string
  links?: { label: string; url: string }[]
}

const ACTIVE_STATUSES = new Set(['documented', 'implemented', 'solver-tuned'])
const naturalCollator = new Intl.Collator(undefined, { numeric: true, sensitivity: 'base' })

const activeGames = (catalog.games as any[]).filter((g) => ACTIVE_STATUSES.has(g.solengine?.status))

const inventorsWithCounts = computed(() => {
  const counts = new Map<string, number>()
  for (const g of activeGames) {
    const invs: string[] = g.inventors && g.inventors.length ? g.inventors : ['traditional']
    for (const slug of invs) {
      counts.set(slug, (counts.get(slug) ?? 0) + 1)
    }
  }
  return (inventorsData.inventors as InventorRecord[])
    .map((inv) => ({
      ...inv,
      gameCount: counts.get(inv.id) ?? 0
    }))
    .filter((inv) => inv.gameCount > 0)
    .sort((a, b) => {
      if (Boolean(a.is_special) !== Boolean(b.is_special)) return a.is_special ? 1 : -1
      return naturalCollator.compare(a.sort_name ?? a.name, b.sort_name ?? b.name)
    })
})

const namedInventors = computed(() => inventorsWithCounts.value.filter((i) => !i.is_special))
const specialGroups = computed(() => inventorsWithCounts.value.filter((i) => i.is_special))

function inventorHref(id: string): string {
  return withBase(`/games/inventors/${id}`)
}
</script>

<template>
  <div class="inv-dir">
    <h2>Named Solitaire Inventors &amp; Designers ({{ namedInventors.length }})</h2>
    <div class="inv-grid">
      <a
        v-for="inv in namedInventors"
        :key="inv.id"
        :href="inventorHref(inv.id)"
        class="inv-card"
      >
        <div class="inv-card-header">
          <h3 class="inv-name">{{ inv.name }}</h3>
          <span class="inv-count">{{ inv.gameCount }} {{ inv.gameCount === 1 ? 'game' : 'games' }}</span>
        </div>
        <div class="inv-meta">
          <span v-if="inv.years">{{ inv.years }}</span>
          <span v-if="inv.years && inv.nationality"> · </span>
          <span v-if="inv.nationality">{{ inv.nationality }}</span>
        </div>
        <p class="inv-bio">{{ inv.bio }}</p>
      </a>
    </div>

    <h2>Collections &amp; Traditional Origins</h2>
    <div class="inv-grid">
      <a
        v-for="inv in specialGroups"
        :key="inv.id"
        :href="inventorHref(inv.id)"
        class="inv-card inv-card-special"
      >
        <div class="inv-card-header">
          <h3 class="inv-name">{{ inv.name }}</h3>
          <span class="inv-count">{{ inv.gameCount }} {{ inv.gameCount === 1 ? 'game' : 'games' }}</span>
        </div>
        <p class="inv-bio">{{ inv.bio }}</p>
      </a>
    </div>
  </div>
</template>

<style scoped>
.inv-grid {
  display: grid;
  grid-template-columns: repeat(auto-fill, minmax(280px, 1fr));
  gap: 1rem;
  margin: 1rem 0 2rem;
}

.inv-card {
  display: flex;
  flex-direction: column;
  gap: 0.45rem;
  padding: 1rem 1.15rem;
  border-radius: 10px;
  border: 1px solid var(--vp-c-divider);
  background: var(--vp-c-bg-soft);
  text-decoration: none;
  color: inherit;
  transition: border-color 0.15s ease, transform 0.15s ease;
}

.inv-card:hover {
  border-color: var(--vp-c-brand-1);
  transform: translateY(-2px);
}

.inv-card-header {
  display: flex;
  justify-content: space-between;
  align-items: baseline;
  gap: 0.5rem;
}

.inv-name {
  margin: 0;
  font-size: 1.05rem;
  font-weight: 600;
  color: var(--vp-c-text-1);
}

.inv-count {
  font-size: 0.78rem;
  padding: 0.15rem 0.5rem;
  border-radius: 999px;
  background: var(--vp-c-default-soft);
  color: var(--vp-c-brand-1);
  font-weight: 600;
  white-space: nowrap;
}

.inv-meta {
  font-size: 0.82rem;
  color: var(--vp-c-text-2);
}

.inv-bio {
  margin: 0;
  font-size: 0.88rem;
  line-height: 1.45;
  color: var(--vp-c-text-2);
}
</style>
