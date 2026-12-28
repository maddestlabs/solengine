<script setup lang="ts">
import { computed, onMounted, ref, watch } from 'vue'
import { useData, withBase } from 'vitepress'
import { highlightedZoneIndices } from '../data/layoutHighlight'

interface Pile {
  id?: string
  role?: string
  x: number
  y: number
  rot?: number
  z?: number
  fan?: [number, number]
}

interface ZoneMeta {
  id: string
  index: number
  label: string
  role: string
  name: string
  desc: string
}

interface CardLayoutDoc {
  spec: string
  name?: string
  mode?: string
  fit?: string
  origin?: string
  card_aspect?: number
  decks?: number
  piles: Pile[]
  ext?: {
    solengine?: {
      game_id?: string
      family?: string
      cl1?: string
      zones?: ZoneMeta[]
    }
  }
}

const props = defineProps<{
  id?: string
  auto?: boolean
}>()

const { frontmatter } = useData()
const gameId = computed(() => {
  if (props.auto && frontmatter.value?.inline_layout) return ''
  if (props.id) return props.id
  const raw = frontmatter.value?.id
  if (Array.isArray(raw)) {
    const first = raw.find((v): v is string => typeof v === 'string' && v.trim().length > 0)
    return first ? first.trim() : ''
  }
  return typeof raw === 'string' ? raw.trim() : ''
})

const doc = ref<CardLayoutDoc | null>(null)
const error = ref<string | null>(null)
const activeZoneId = ref<string | null>(null)
const showJson = ref(false)
const showZoneGuide = ref(false)
const copied = ref<'json' | 'cl1' | null>(null)

const ROLE_PALETTE: Record<string, { fill: string; stroke: string; text: string; title: string }> = {
  stock:      { fill: '#243447', stroke: '#6ea8d8', text: '#cfe7fa', title: 'Stock' },
  waste:      { fill: '#3a2f1d', stroke: '#d9a24c', text: '#fbe4b4', title: 'Waste' },
  foundation: { fill: '#3b2e14', stroke: '#f0cc5c', text: '#fff0ba', title: 'Foundation' },
  reserve:    { fill: '#3d241c', stroke: '#e08a57', text: '#ffd2b8', title: 'Reserve' },
  freecell:   { fill: '#3d241c', stroke: '#e08a57', text: '#ffd2b8', title: 'FreeCell' },
  tableau:    { fill: '#1f3328', stroke: '#74c69d', text: '#e8f7ee', title: 'Tableau' },
}

async function loadLayout(id: string) {
  if (!id) {
    doc.value = null
    error.value = null
    activeZoneId.value = null
    return
  }
  error.value = null
  doc.value = null
  activeZoneId.value = null
  try {
    const res = await fetch(withBase(`/layouts/${id}.sollayout.json`))
    if (!res.ok) throw new Error(`Layout not found (${res.status})`)
    doc.value = await res.json()
  } catch (e: any) {
    error.value = props.auto ? null : (e?.message || 'Unable to load layout')
  }
}

onMounted(() => loadLayout(gameId.value))
watch(gameId, (next) => loadLayout(next))

const zoneMetaMap = computed(() => {
  const map = new Map<string, ZoneMeta>()
  for (const z of doc.value?.ext?.solengine?.zones || []) {
    map.set(z.id, z)
  }
  return map
})

const geom = computed(() => {
  const d = doc.value
  if (!d || !d.piles.length) return null
  const aspect = d.card_aspect || 1.4
  const sorted = [...d.piles].sort((a, b) => (a.z || 0) - (b.z || 0))
  let minX = Infinity, maxX = -Infinity, minY = Infinity, maxY = -Infinity
  for (const p of sorted) {
    const rad = ((p.rot || 0) * Math.PI) / 180
    const ca = Math.abs(Math.cos(rad))
    const sa = Math.abs(Math.sin(rad))
    const hw = 0.5 * ca + 0.5 * aspect * sa
    const hh = 0.5 * sa + 0.5 * aspect * ca
    const fx = p.fan ? p.fan[0] * 2 : 0
    const fy = p.fan ? p.fan[1] * 2 : 0
    minX = Math.min(minX, p.x - hw, p.x + fx - hw)
    maxX = Math.max(maxX, p.x + hw, p.x + fx + hw)
    minY = Math.min(minY, p.y - hh, p.y + fy - hh)
    maxY = Math.max(maxY, p.y + hh, p.y + fy + hh)
  }
  const pad = 0.65
  const vx = minX - pad
  const vy = minY - pad
  const vw = Math.max(2, maxX - minX + pad * 2)
  const vh = Math.max(2, maxY - minY + pad * 2)
  return { aspect, piles: sorted, viewBox: `${vx.toFixed(2)} ${vy.toFixed(2)} ${vw.toFixed(2)} ${vh.toFixed(2)}` }
})

const presentRoles = computed(() => {
  const seen = new Set<string>()
  for (const p of doc.value?.piles || []) {
    seen.add(p.role || 'tableau')
  }
  return Array.from(seen).map((r) => ({
    role: r,
    ...(ROLE_PALETTE[r] || ROLE_PALETTE.tableau),
  }))
})

const activeZone = computed<ZoneMeta | null>(() => {
  if (activeZoneId.value) {
    return zoneMetaMap.value.get(activeZoneId.value) || null
  }
  if (highlightedZoneIndices.value.length > 0) {
    const first = highlightedZoneIndices.value[0]
    for (const z of zoneMetaMap.value.values()) {
      if (z.index === first) return z
    }
  }
  return null
})

const hasAnyHighlight = computed(
  () => Boolean(activeZoneId.value) || highlightedZoneIndices.value.length > 0
)

function isPileExternallyHighlighted(pile: Pile): boolean {
  if (highlightedZoneIndices.value.length === 0 || !pile.id) return false
  const meta = zoneMetaMap.value.get(pile.id)
  return Boolean(meta && highlightedZoneIndices.value.includes(meta.index))
}

const cleanJson = computed(() => {
  if (!doc.value) return ''
  const { ext: _ext, ...pure } = doc.value
  return JSON.stringify(pure, null, 2)
})

const zoneGroups = computed(() => {
  const groups: { name: string; role: string; desc: string; indices: number[] }[] = []
  const byKey = new Map<string, { name: string; role: string; desc: string; indices: number[] }>()
  for (const z of doc.value?.ext?.solengine?.zones || []) {
    const key = `${z.role}::${z.name}`
    let g = byKey.get(key)
    if (!g) {
      g = { name: z.name, role: z.role, desc: z.desc, indices: [] }
      byKey.set(key, g)
      groups.push(g)
    }
    g.indices.push(z.index)
  }
  return groups.map((g) => {
    const sorted = [...g.indices].sort((a, b) => a - b)
    const rangeStr =
      sorted.length === 1
        ? `Z${sorted[0]}`
        : sorted[sorted.length - 1] - sorted[0] === sorted.length - 1
          ? `Z${sorted[0]}–Z${sorted[sorted.length - 1]}`
          : sorted.map((n) => `Z${n}`).join(', ')
    return { ...g, rangeStr }
  })
})

const cl1Code = computed(() => doc.value?.ext?.solengine?.cl1 || '')
const downloadJsonHref = computed(() => withBase(`/layouts/${gameId.value}.sollayout.json`))
const downloadSvgHref = computed(() => withBase(`/layouts/${gameId.value}.svg`))

async function copyText(kind: 'json' | 'cl1') {
  const text = kind === 'json' ? cleanJson.value : cl1Code.value
  if (!text) return
  try {
    await navigator.clipboard.writeText(text)
    copied.value = kind
    setTimeout(() => {
      if (copied.value === kind) copied.value = null
    }, 1800)
  } catch {
    // clipboard unavailable
  }
}

function isGroupHighlighted(pile: Pile): boolean {
  if (isPileExternallyHighlighted(pile)) return true
  if (!activeZoneId.value || !activeZone.value) return false
  const meta = pile.id ? zoneMetaMap.value.get(pile.id) : null
  if (meta && meta.name === activeZone.value.name) return true
  return (pile.role || 'tableau') === activeZone.value.role
}
</script>

<template>
  <div v-if="doc && geom" class="gld-card">
    <div class="gld-header">
      <div class="gld-title">
        <strong>Layout Blueprint</strong>
        <span class="gld-spec-badge">card-layout/1</span>
      </div>
      <div class="gld-legend">
        <span v-for="r in presentRoles" :key="r.role" class="gld-legend-item">
          <span class="gld-swatch" :style="{ background: r.fill, borderColor: r.stroke }" />
          {{ r.title }}
        </span>
      </div>
    </div>

    <div class="gld-stage" @mouseleave="activeZoneId = null">
      <svg :viewBox="geom.viewBox" class="gld-svg" role="img" :aria-label="`${doc.name || gameId} card-layout/1 diagram`">
        <defs>
          <radialGradient id="gldFelt" cx="50%" cy="44%" r="68%">
            <stop offset="0%" stop-color="#1c3829" />
            <stop offset="100%" stop-color="#0f1f17" />
          </radialGradient>
        </defs>
        <rect x="-100" y="-100" width="200" height="200" fill="url(#gldFelt)" />

        <g
          v-for="(p, idx) in geom.piles"
          :key="p.id || idx"
          class="gld-pile"
          :class="{
            'is-active': activeZoneId === p.id || isPileExternallyHighlighted(p),
            'is-sibling': activeZoneId && activeZoneId !== p.id && isGroupHighlighted(p),
            'is-dimmed': hasAnyHighlight && !isGroupHighlighted(p),
          }"
          :transform="p.rot ? `rotate(${p.rot} ${p.x} ${p.y})` : undefined"
          tabindex="0"
          @mouseenter="activeZoneId = p.id || null"
          @focus="activeZoneId = p.id || null"
          @click="activeZoneId = activeZoneId === p.id ? null : (p.id || null)"
        >
          <title>{{ (p.id && zoneMetaMap.get(p.id)?.name) || (p.role || 'tableau') }}{{ p.id && zoneMetaMap.get(p.id) ? ` (Zone ${zoneMetaMap.get(p.id)?.index})` : '' }}{{ p.id && zoneMetaMap.get(p.id)?.desc ? ' — ' + zoneMetaMap.get(p.id)?.desc : '' }}</title>
          <rect
            :x="p.x - 0.5"
            :y="p.y - geom.aspect * 0.5"
            width="1"
            :height="geom.aspect"
            rx="0.08"
            :fill="(ROLE_PALETTE[p.role || 'tableau'] || ROLE_PALETTE.tableau).fill"
            :stroke="(ROLE_PALETTE[p.role || 'tableau'] || ROLE_PALETTE.tableau).stroke"
            stroke-width="0.045"
          />
          <template v-if="p.fan && (Math.abs(p.fan[0]) > 0.02 || Math.abs(p.fan[1]) > 0.02)">
            <rect
              v-for="k in 2"
              :key="k"
              :x="p.x - 0.5 + p.fan[0] * k"
              :y="p.y - geom.aspect * 0.5 + p.fan[1] * k"
              width="1"
              :height="geom.aspect"
              rx="0.08"
              :fill="(ROLE_PALETTE[p.role || 'tableau'] || ROLE_PALETTE.tableau).fill"
              :stroke="(ROLE_PALETTE[p.role || 'tableau'] || ROLE_PALETTE.tableau).stroke"
              :fill-opacity="0.42 - 0.12 * k"
              stroke-opacity="0.72"
              stroke-width="0.032"
              stroke-dasharray="0.08 0.06"
            />
          </template>
          <text
            :x="p.x"
            :y="p.y - 0.02"
            text-anchor="middle"
            font-family="ui-monospace, SFMono-Regular, Menlo, Consolas, monospace"
            font-size="0.22"
            font-weight="700"
            :fill="(ROLE_PALETTE[p.role || 'tableau'] || ROLE_PALETTE.tableau).text"
          >
            {{ (p.id && zoneMetaMap.get(p.id)?.label) || (p.role || 'T').slice(0, 3).toUpperCase() }}
          </text>
          <text
            v-if="p.id && zoneMetaMap.get(p.id)"
            :x="p.x"
            :y="p.y + 0.25"
            text-anchor="middle"
            font-family="ui-monospace, SFMono-Regular, Menlo, Consolas, monospace"
            font-size="0.16"
            font-weight="500"
            :fill="(ROLE_PALETTE[p.role || 'tableau'] || ROLE_PALETTE.tableau).stroke"
            opacity="0.88"
          >
            Z{{ zoneMetaMap.get(p.id)?.index }}
          </text>
        </g>
      </svg>
    </div>

    <div class="gld-inspector">
      <template v-if="activeZone">
        <span
          class="gld-role-pill"
          :style="{
            background: (ROLE_PALETTE[activeZone.role] || ROLE_PALETTE.tableau).fill,
            borderColor: (ROLE_PALETTE[activeZone.role] || ROLE_PALETTE.tableau).stroke,
            color: (ROLE_PALETTE[activeZone.role] || ROLE_PALETTE.tableau).text,
          }"
        >
          Zone {{ activeZone.index }} · {{ activeZone.role }}
        </span>
        <strong>{{ activeZone.name }}</strong>
        <span v-if="activeZone.desc" class="gld-desc">{{ activeZone.desc }}</span>
      </template>
      <span v-else class="gld-hint">
        Hover or tap any pile to inspect its zone role and rules.
      </span>
    </div>

    <div class="gld-actions">
      <button v-if="zoneGroups.length" type="button" class="gld-btn" @click="showZoneGuide = !showZoneGuide">
        {{ showZoneGuide ? 'Hide' : 'Zone' }} Text Guide
      </button>
      <button type="button" class="gld-btn" @click="showJson = !showJson">
        {{ showJson ? 'Hide' : 'View' }} card-layout/1 JSON
      </button>
      <button type="button" class="gld-btn" @click="copyText('json')">
        {{ copied === 'json' ? 'Copied JSON!' : 'Copy JSON' }}
      </button>
      <button v-if="cl1Code" type="button" class="gld-btn" @click="copyText('cl1')">
        {{ copied === 'cl1' ? 'Copied CL1!' : 'Copy CL1: Code' }}
      </button>
      <a class="gld-link" :href="downloadJsonHref" :download="`${gameId}.sollayout.json`">
        .sollayout.json
      </a>
      <a class="gld-link" :href="downloadSvgHref" :download="`${gameId}.svg`">
        .svg
      </a>
    </div>

    <ul v-if="showZoneGuide && zoneGroups.length" class="gld-zone-guide">
      <li
        v-for="g in zoneGroups"
        :key="`${g.role}-${g.name}`"
        class="gld-zone-row"
        @mouseenter="highlightedZoneIndices = g.indices"
        @mouseleave="highlightedZoneIndices = []"
      >
        <span
          class="gld-role-pill"
          :style="{
            background: (ROLE_PALETTE[g.role] || ROLE_PALETTE.tableau).fill,
            borderColor: (ROLE_PALETTE[g.role] || ROLE_PALETTE.tableau).stroke,
            color: (ROLE_PALETTE[g.role] || ROLE_PALETTE.tableau).text,
          }"
        >
          {{ g.rangeStr }}
        </span>
        <strong>{{ g.name }}</strong>
        <span v-if="g.desc" class="gld-desc">— {{ g.desc }}</span>
      </li>
    </ul>

    <pre v-if="showJson" class="gld-json"><code>{{ cleanJson }}</code></pre>
  </div>
  <div v-else-if="error" class="gld-error">{{ error }}</div>
</template>

<style scoped>
.gld-card {
  margin: 1.25rem 0;
  border: 1px solid var(--vp-c-divider);
  border-radius: 10px;
  overflow: hidden;
  background: var(--vp-c-bg-soft);
}
.gld-header {
  display: flex;
  flex-wrap: wrap;
  justify-content: space-between;
  align-items: center;
  gap: 0.5rem 1rem;
  padding: 0.65rem 0.9rem;
  border-bottom: 1px solid var(--vp-c-divider);
}
.gld-title {
  display: flex;
  align-items: center;
  gap: 0.5rem;
  font-size: 0.92rem;
}
.gld-spec-badge {
  font-family: var(--vp-font-family-mono);
  font-size: 0.72rem;
  padding: 0.1rem 0.45rem;
  border-radius: 999px;
  background: var(--vp-c-brand-soft);
  color: var(--vp-c-brand-1);
}
.gld-legend {
  display: flex;
  flex-wrap: wrap;
  gap: 0.65rem;
  font-size: 0.78rem;
  color: var(--vp-c-text-2);
}
.gld-legend-item {
  display: inline-flex;
  align-items: center;
  gap: 0.3rem;
}
.gld-swatch {
  width: 10px;
  height: 12px;
  border-radius: 2px;
  border: 1.5px solid;
  display: inline-block;
}
.gld-stage {
  background: #0f1f17;
  padding: 0.35rem;
}
.gld-svg {
  width: 100%;
  max-height: 360px;
  display: block;
}
.gld-pile {
  cursor: pointer;
  transition: opacity 0.14s ease;
  outline: none;
}
.gld-pile.is-dimmed {
  opacity: 0.42;
}
.gld-pile:hover rect:first-of-type,
.gld-pile.is-active rect:first-of-type {
  stroke-width: 0.095;
  stroke: #ffffff;
}
.gld-inspector {
  height: 3.75rem;
  padding: 0.45rem 0.9rem;
  display: flex;
  flex-wrap: wrap;
  align-items: center;
  align-content: center;
  gap: 0.3rem 0.6rem;
  overflow: hidden;
  font-size: 0.83rem;
  line-height: 1.3;
  border-top: 1px solid var(--vp-c-divider);
  background: var(--vp-c-bg);
}
.gld-role-pill {
  font-family: var(--vp-font-family-mono);
  font-size: 0.72rem;
  padding: 0.1rem 0.45rem;
  border-radius: 4px;
  border: 1px solid;
}
.gld-desc {
  color: var(--vp-c-text-2);
}
.gld-hint {
  color: var(--vp-c-text-3);
  font-size: 0.82rem;
}
.gld-actions {
  display: flex;
  flex-wrap: wrap;
  align-items: center;
  gap: 0.45rem;
  padding: 0.55rem 0.9rem;
  border-top: 1px solid var(--vp-c-divider);
}
.gld-btn {
  font-size: 0.78rem;
  padding: 0.28rem 0.65rem;
  border-radius: 6px;
  border: 1px solid var(--vp-c-divider);
  background: var(--vp-c-bg);
  color: var(--vp-c-text-1);
  cursor: pointer;
}
.gld-btn:hover {
  border-color: var(--vp-c-brand-1);
  color: var(--vp-c-brand-1);
}
.gld-link {
  font-family: var(--vp-font-family-mono);
  font-size: 0.76rem;
  margin-left: 0.35rem;
  color: var(--vp-c-brand-1);
  text-decoration: none;
}
.gld-link:hover {
  text-decoration: underline;
}
.gld-zone-guide {
  margin: 0;
  padding: 0.7rem 1rem;
  list-style: none;
  display: flex;
  flex-direction: column;
  gap: 0.45rem;
  border-top: 1px solid var(--vp-c-divider);
  background: var(--vp-c-bg);
  font-size: 0.84rem;
}
.gld-zone-row {
  display: flex;
  flex-wrap: wrap;
  align-items: baseline;
  gap: 0.4rem;
  cursor: default;
}
.gld-json {
  margin: 0;
  padding: 0.85rem 1rem;
  max-height: 320px;
  overflow: auto;
  font-size: 0.78rem;
  line-height: 1.45;
  border-top: 1px solid var(--vp-c-divider);
  background: var(--vp-code-block-bg);
}
.gld-error {
  font-size: 0.82rem;
  color: var(--vp-c-danger-1);
  margin: 0.5rem 0;
}
</style>
