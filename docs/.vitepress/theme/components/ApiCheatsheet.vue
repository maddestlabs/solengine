<script setup lang="ts">
import { computed, ref } from 'vue'
import { withBase } from 'vitepress'
import apiData from '../../../engine/api-data.json'

interface ApiItem {
  sig: string
  desc: string
}

interface ApiGroup {
  name: string
  items: ApiItem[]
}

interface ApiModule {
  id: string
  title: string
  badge: string
  accent: string
  guide: string
  summary: string
  groups: ApiGroup[]
}

const modules = apiData.modules as ApiModule[]
const query = ref('')
const activeModule = ref('ALL')
const copiedSig = ref<string | null>(null)
let copyTimer: ReturnType<typeof setTimeout> | null = null

const totalEntries = computed(() =>
  modules.reduce(
    (sum, m) => sum + m.groups.reduce((gs, g) => gs + g.items.length, 0),
    0
  )
)

const filteredModules = computed(() => {
  const q = query.value.trim().toLowerCase()
  return modules
    .filter((m) => activeModule.value === 'ALL' || m.id === activeModule.value)
    .map((m) => {
      if (!q) return m
      const groups = m.groups
        .map((g) => ({
          ...g,
          items: g.items.filter(
            (it) =>
              it.sig.toLowerCase().includes(q) ||
              it.desc.toLowerCase().includes(q) ||
              g.name.toLowerCase().includes(q) ||
              m.title.toLowerCase().includes(q)
          )
        }))
        .filter((g) => g.items.length > 0)
      return { ...m, groups }
    })
    .filter((m) => m.groups.length > 0)
})

const visibleEntries = computed(() =>
  filteredModules.value.reduce(
    (sum, m) => sum + m.groups.reduce((gs, g) => gs + g.items.length, 0),
    0
  )
)

async function copySignature(sig: string) {
  const clean = sig.split(' / ')[0].trim()
  try {
    await navigator.clipboard.writeText(clean)
    copiedSig.value = sig
    if (copyTimer) clearTimeout(copyTimer)
    copyTimer = setTimeout(() => {
      copiedSig.value = null
    }, 1200)
  } catch {
    // Clipboard unavailable
  }
}

function reset() {
  query.value = ''
  activeModule.value = 'ALL'
}
</script>

<template>
  <div class="sol-cheatsheet">
    <!-- Sticky Filter Bar -->
    <div class="cs-toolbar">
      <div class="cs-search-row">
        <input
          v-model="query"
          type="search"
          class="cs-search"
          placeholder="Filter API signatures or descriptions (e.g. move_cards, baroque, worley, audio)..."
          aria-label="Filter SolEngine API cheatsheet"
        />
        <span class="cs-count">
          <strong>{{ visibleEntries }}</strong> / {{ totalEntries }} entries
        </span>
        <button
          v-if="query || activeModule !== 'ALL'"
          type="button"
          class="cs-reset"
          @click="reset"
        >
          Reset
        </button>
      </div>

      <div class="cs-pills">
        <button
          type="button"
          class="cs-pill"
          :class="{ active: activeModule === 'ALL' }"
          @click="activeModule = 'ALL'"
        >
          All Modules ({{ modules.length }})
        </button>
        <button
          v-for="m in modules"
          :key="m.id"
          type="button"
          class="cs-pill"
          :class="{ active: activeModule === m.id }"
          :style="activeModule === m.id ? { borderColor: m.accent, color: m.accent } : {}"
          @click="activeModule = activeModule === m.id ? 'ALL' : m.id"
        >
          <span class="cs-dot" :style="{ backgroundColor: m.accent }" />
          {{ m.badge }}
        </button>
      </div>
    </div>

    <!-- Empty State -->
    <div v-if="filteredModules.length === 0" class="cs-empty">
      <p>No API entries match <code>{{ query }}</code>.</p>
      <button type="button" class="cs-reset" @click="reset">Clear filter</button>
    </div>

    <!-- Color-Coded Module Bands -->
    <section
      v-for="mod in filteredModules"
      :key="mod.id"
      :id="mod.id"
      class="cs-module"
      :style="{ '--mod-accent': mod.accent }"
    >
      <header class="cs-module-head">
        <div class="cs-module-title-wrap">
          <span class="cs-module-badge">{{ mod.badge }}</span>
          <h2 class="cs-module-title">{{ mod.title }}</h2>
        </div>
        <a :href="withBase(mod.guide)" class="cs-guide-link">Deep Guide →</a>
      </header>
      <p class="cs-module-summary">{{ mod.summary }}</p>

      <div v-for="group in mod.groups" :key="group.name" class="cs-group">
        <div class="cs-group-title">// {{ group.name }}</div>
        <div class="cs-rows">
          <button
            v-for="item in group.items"
            :key="item.sig"
            type="button"
            class="cs-row"
            :title="'Click to copy: ' + item.sig.split(' / ')[0]"
            @click="copySignature(item.sig)"
          >
            <code class="cs-sig">{{ item.sig }}</code>
            <span class="cs-desc">
              <span v-if="copiedSig === item.sig" class="cs-copied">Copied!</span>
              <template v-else>// {{ item.desc }}</template>
            </span>
          </button>
        </div>
      </div>
    </section>
  </div>
</template>

<style scoped>
.sol-cheatsheet {
  margin-top: 1rem;
}

.cs-toolbar {
  position: sticky;
  top: var(--vp-nav-height, 64px);
  z-index: 20;
  background: var(--sol-card-bg);
  border: 1px solid var(--sol-card-border);
  border-radius: 10px;
  padding: 0.85rem 1rem;
  margin-bottom: 1.5rem;
  box-shadow: 0 10px 26px rgba(0, 0, 0, 0.28);
  backdrop-filter: blur(8px);
}

.cs-search-row {
  display: flex;
  flex-wrap: wrap;
  align-items: center;
  gap: 0.65rem;
  margin-bottom: 0.65rem;
}

.cs-search {
  flex: 1 1 280px;
  padding: 0.5rem 0.8rem;
  border-radius: 7px;
  border: 1px solid var(--vp-c-border);
  background: var(--vp-c-bg);
  color: var(--vp-c-text-1);
  font-size: 0.88rem;
  outline: none;
}

.cs-search:focus {
  border-color: var(--sol-brass-bright);
}

.cs-count {
  font-size: 0.8rem;
  color: var(--vp-c-text-2);
  white-space: nowrap;
}

.cs-reset {
  padding: 0.36rem 0.7rem;
  border-radius: 6px;
  border: 1px solid var(--sol-copper);
  background: transparent;
  color: var(--sol-copper);
  font-size: 0.78rem;
  font-weight: 600;
  cursor: pointer;
}

.cs-pills {
  display: flex;
  flex-wrap: wrap;
  gap: 0.38rem;
}

.cs-pill {
  display: inline-flex;
  align-items: center;
  gap: 0.38rem;
  padding: 0.22rem 0.58rem;
  border-radius: 6px;
  border: 1px solid var(--vp-c-divider);
  background: var(--vp-c-bg);
  color: var(--vp-c-text-2);
  font-family: var(--vp-font-family-mono);
  font-size: 0.75rem;
  cursor: pointer;
  transition: all 0.14s ease;
}

.cs-pill:hover {
  border-color: var(--sol-brass-mid);
  color: var(--vp-c-text-1);
}

.cs-pill.active {
  background: var(--vp-c-bg-soft);
  font-weight: 600;
}

.cs-dot {
  width: 7px;
  height: 7px;
  border-radius: 50%;
  display: inline-block;
}

.cs-module {
  border: 1px solid var(--vp-c-divider);
  border-left: 4px solid var(--mod-accent);
  border-radius: 10px;
  background: var(--sol-card-bg);
  padding: 1rem 1.15rem 1.15rem;
  margin-bottom: 1.35rem;
}

.cs-module-head {
  display: flex;
  flex-wrap: wrap;
  justify-content: space-between;
  align-items: center;
  gap: 0.5rem;
}

.cs-module-title-wrap {
  display: flex;
  align-items: center;
  gap: 0.6rem;
}

.cs-module-badge {
  font-family: var(--vp-font-family-mono);
  font-size: 0.74rem;
  font-weight: 700;
  padding: 0.15rem 0.5rem;
  border-radius: 5px;
  background: rgba(255, 255, 255, 0.05);
  border: 1px solid var(--mod-accent);
  color: var(--mod-accent);
}

.cs-module-title {
  margin: 0 !important;
  padding: 0 !important;
  border: none !important;
  font-family: var(--sol-font-display);
  font-size: 1.15rem !important;
  color: var(--vp-c-text-1);
}

.cs-guide-link {
  font-size: 0.8rem;
  font-weight: 600;
  color: var(--mod-accent) !important;
  text-decoration: none !important;
}

.cs-guide-link:hover {
  text-decoration: underline !important;
}

.cs-module-summary {
  margin: 0.35rem 0 0.85rem !important;
  font-size: 0.84rem;
  color: var(--vp-c-text-2);
}

.cs-group {
  margin-top: 0.85rem;
}

.cs-group-title {
  font-family: var(--vp-font-family-mono);
  font-size: 0.76rem;
  font-weight: 600;
  color: var(--mod-accent);
  margin-bottom: 0.35rem;
  opacity: 0.92;
}

.cs-rows {
  display: flex;
  flex-direction: column;
  border: 1px solid var(--vp-c-divider);
  border-radius: 7px;
  overflow: hidden;
}

.cs-row {
  display: grid;
  grid-template-columns: minmax(260px, 1.15fr) minmax(240px, 1fr);
  gap: 0.65rem 1.1rem;
  align-items: baseline;
  text-align: left;
  width: 100%;
  padding: 0.38rem 0.7rem;
  border: none;
  border-bottom: 1px solid var(--vp-c-divider);
  background: var(--vp-c-bg);
  cursor: pointer;
  transition: background-color 0.12s ease;
}

.cs-row:last-child {
  border-bottom: none;
}

.cs-row:hover {
  background: var(--vp-c-bg-soft);
}

.cs-sig {
  font-family: var(--vp-font-family-mono);
  font-size: 0.77rem;
  font-weight: 500;
  color: var(--vp-c-text-1);
  background: transparent !important;
  padding: 0 !important;
  word-break: break-word;
}

.cs-desc {
  font-family: var(--vp-font-family-mono);
  font-size: 0.74rem;
  color: var(--vp-c-text-2);
  line-height: 1.4;
}

.cs-copied {
  color: var(--sol-brass-bright);
  font-weight: 700;
}

.cs-empty {
  text-align: center;
  padding: 2rem 1rem;
  border: 1px dashed var(--vp-c-border);
  border-radius: 10px;
  color: var(--vp-c-text-2);
}

@media (max-width: 760px) {
  .cs-row {
    grid-template-columns: 1fr;
    gap: 0.15rem;
  }
}
</style>
