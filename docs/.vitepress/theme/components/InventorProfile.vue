<script setup lang="ts">
import { computed } from 'vue'
import { withBase } from 'vitepress'
import catalog from '../../../games/catalog.json'
import inventorsData from '../../../games/inventors.json'
import GameLayoutSprite from './GameLayoutSprite.vue'
import GameLayoutIcon from './GameLayoutIcon.vue'

const props = defineProps<{ slug: string }>()

interface InventorRecord {
  id: string
  name: string
  years?: string
  nationality?: string
  era?: string
  bio: string
  links?: { label: string; url: string }[]
}

const ACTIVE_STATUSES = new Set(['documented', 'implemented', 'solver-tuned'])
const naturalCollator = new Intl.Collator(undefined, { numeric: true, sensitivity: 'base' })
const skillLabels: Record<number, string> = {
  1: 'Pure Luck',
  2: 'Mostly Luck',
  3: 'Balanced',
  4: 'Mostly Skill',
  5: 'Pure Skill'
}

const inventor = computed(() =>
  (inventorsData.inventors as InventorRecord[]).find((i) => i.id === props.slug)
)

const games = computed(() =>
  (catalog.games as any[])
    .filter((g) => {
      if (!ACTIVE_STATUSES.has(g.solengine?.status)) return false
      const invs: string[] = g.inventors && g.inventors.length ? g.inventors : ['traditional']
      return invs.includes(props.slug)
    })
    .sort((a, b) => (b.popularity ?? 30) - (a.popularity ?? 30) || naturalCollator.compare(a.name, b.name))
)

function docUrl(docPath: string | null): string | null {
  if (!docPath) return null
  return withBase('/games/' + docPath.replace(/\.md$/, ''))
}
</script>

<template>
  <div v-if="inventor" class="inv-profile">
    <p class="inv-breadcrumb">
      <a :href="withBase('/games/')">← Game Library</a> ·
      <a :href="withBase('/games/inventors/')">All Inventors</a>
    </p>

    <h1>{{ inventor.name }}</h1>

    <div class="inv-meta-bar">
      <span v-if="inventor.years" class="inv-pill">{{ inventor.years }}</span>
      <span v-if="inventor.nationality" class="inv-pill">{{ inventor.nationality }}</span>
      <span class="inv-pill"><strong>{{ games.length }}</strong> {{ games.length === 1 ? 'Game' : 'Games' }} in SolEngine</span>
    </div>

    <p class="inv-bio-full">{{ inventor.bio }}</p>

    <div v-if="inventor.links && inventor.links.length" class="inv-links">
      <a
        v-for="link in inventor.links"
        :key="link.url"
        :href="link.url"
        target="_blank"
        rel="noreferrer"
        class="inv-ext-link"
      >
        {{ link.label }} ↗
      </a>
    </div>

    <h2>Games in SolEngine ({{ games.length }})</h2>

    <GameLayoutSprite />
    <div class="inv-games-grid">
      <article v-for="g in games" :key="g.id" class="inv-game-card">
        <div class="inv-game-top">
          <GameLayoutIcon :game-id="g.id" size="sm" />
          <div class="inv-game-heading">
            <div class="inv-game-family">{{ g.family }}</div>
            <h3 class="inv-game-title">
              <a v-if="g.solengine?.doc" :href="docUrl(g.solengine.doc)!">{{ g.name }}</a>
              <span v-else>{{ g.name }}</span>
            </h3>
          </div>
        </div>
        <div class="inv-game-tags">
          <span class="inv-tag">{{ skillLabels[g.skill_level ?? 3] }}</span>
          <span class="inv-tag">{{ g.decks }} {{ g.decks === 1 ? 'Deck' : 'Decks' }}</span>
          <span class="inv-tag">{{ g.visibility }}</span>
        </div>
        <div class="inv-game-actions">
          <a :href="g.solengine.play_url" target="_blank" rel="noreferrer" class="inv-btn-play">
            Play ↗
          </a>
          <a v-if="g.solengine?.doc" :href="docUrl(g.solengine.doc)!" class="inv-btn-spec">
            Read Spec
          </a>
        </div>
      </article>
    </div>
  </div>
</template>

<style scoped>
.inv-breadcrumb {
  font-size: 0.88rem;
  margin-bottom: 0.5rem;
}

.inv-meta-bar {
  display: flex;
  flex-wrap: wrap;
  gap: 0.5rem;
  margin: 0.75rem 0 1rem;
}

.inv-pill {
  font-size: 0.82rem;
  padding: 0.2rem 0.6rem;
  border-radius: 999px;
  background: var(--vp-c-bg-soft);
  border: 1px solid var(--vp-c-divider);
}

.inv-bio-full {
  font-size: 1.02rem;
  line-height: 1.65;
}

.inv-links {
  display: flex;
  flex-wrap: wrap;
  gap: 0.75rem;
  margin: 1rem 0 1.5rem;
}

.inv-ext-link {
  font-size: 0.9rem;
  font-weight: 500;
}

.inv-games-grid {
  display: grid;
  grid-template-columns: repeat(auto-fill, minmax(240px, 1fr));
  gap: 0.9rem;
  margin-top: 1rem;
}

.inv-game-card {
  display: flex;
  flex-direction: column;
  gap: 0.45rem;
  padding: 0.95rem 1.05rem;
  border-radius: 10px;
  border: 1px solid var(--vp-c-divider);
  background: var(--vp-c-bg-soft);
}

.inv-game-top {
  display: flex;
  align-items: flex-start;
  gap: 0.6rem;
}

.inv-game-heading {
  flex: 1;
  min-width: 0;
}

.inv-game-family {
  font-size: 0.74rem;
  text-transform: uppercase;
  letter-spacing: 0.04em;
  color: var(--vp-c-text-2);
}

.inv-game-title {
  margin: 0;
  font-size: 1.02rem;
}

.inv-game-tags {
  display: flex;
  flex-wrap: wrap;
  gap: 0.35rem;
}

.inv-tag {
  font-size: 0.74rem;
  padding: 0.12rem 0.45rem;
  border-radius: 6px;
  background: var(--vp-c-default-soft);
  color: var(--vp-c-text-2);
}

.inv-game-actions {
  display: flex;
  gap: 0.5rem;
  margin-top: auto;
  padding-top: 0.4rem;
}

.inv-btn-play,
.inv-btn-spec {
  font-size: 0.82rem;
  font-weight: 600;
  padding: 0.3rem 0.65rem;
  border-radius: 6px;
  text-decoration: none;
}

.inv-btn-play {
  background: var(--vp-c-brand-1);
  color: var(--vp-c-bg);
}

.inv-btn-spec {
  border: 1px solid var(--vp-c-divider);
  color: var(--vp-c-text-1);
}
</style>
