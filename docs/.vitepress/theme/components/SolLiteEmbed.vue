<script setup lang="ts">
import { computed, onBeforeUnmount, onMounted, ref, watch } from 'vue'
import { useData, useRoute, withBase } from 'vitepress'

const { frontmatter } = useData()
const route = useRoute()

const embedRef = ref<HTMLElement | null>(null)
const iframeRef = ref<HTMLIFrameElement | null>(null)
const activeIdx = ref(0)
const mobileMode = ref<'play' | 'video'>('play')
const liveSeed = ref<number | null>(null)
let visObserver: IntersectionObserver | null = null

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

const eatsFile = computed<string>(() => {
  const raw = frontmatter.value?.eatscript
  if (typeof raw !== 'string') return ''
  const m = raw.match(/([^/\\]+\.eats)/i)
  return m ? m[1] : ''
})

const gameName = computed<string>(() => (frontmatter.value?.name as string) || 'Solitaire')

const videoId = computed<string | null>(() => {
  const v = frontmatter.value?.video
  return typeof v === 'string' && v.trim().length > 0 ? v.trim() : null
})

const hasGame = computed(() => gameIds.value.length > 0)

const activeGameId = computed(() => gameIds.value[activeIdx.value] || gameIds.value[0] || '')

// Initial iframe URL (locked while browsing game pages so route & variant changes
// reuse the live SolLite WASM instance via fast postMessage instead of cold-booting)
const iframeBaseGame = ref('')
const iframeBaseFile = ref('')
const iframeLoaded = ref(false)
let pendingSwitch: { game: string; file: string } | null = null

function postSwitch(game: string, file: string) {
  const win = iframeRef.value?.contentWindow
  if (iframeLoaded.value && win) {
    win.postMessage({ type: 'sollite:switch', game, file, instant: true }, '*')
    pendingSwitch = null
  } else {
    pendingSwitch = { game, file }
  }
}

function onIframeLoad() {
  iframeLoaded.value = true
  if (pendingSwitch) {
    const { game, file } = pendingSwitch
    pendingSwitch = null
    iframeRef.value?.contentWindow?.postMessage(
      { type: 'sollite:switch', game, file, instant: true },
      '*'
    )
  }
}

function syncRouteDefaults() {
  activeIdx.value = 0
  mobileMode.value = 'play'
  liveSeed.value = null
  const nextGame = gameIds.value[0] || ''
  const nextFile = eatsFile.value

  if (!nextGame) {
    // Navigated to a non-game page — allow v-if to unmount the iframe cleanly
    iframeBaseGame.value = ''
    iframeBaseFile.value = ''
    iframeLoaded.value = false
    pendingSwitch = null
    return
  }

  if (!iframeBaseGame.value) {
    // First game page visited: boot SolLite directly into this game
    iframeBaseGame.value = nextGame
    iframeBaseFile.value = nextFile
    pendingSwitch = null
  } else {
    // Already mounted on a game page: switch in-place without reloading WASM
    postSwitch(nextGame, nextFile)
  }
}

watch(() => route.path, syncRouteDefaults, { immediate: true })

const iframeSrc = computed(() => {
  if (!iframeBaseGame.value) return ''
  const params = new URLSearchParams()
  params.set('embed', '1')
  params.set('instant', '1')
  params.set('game', iframeBaseGame.value)
  if (iframeBaseFile.value) params.set('file', iframeBaseFile.value)
  return `${withBase('/sollite/index.html')}?${params.toString()}`
})

const fullEngineUrl = computed(() => {
  if (!activeGameId.value) return 'https://solitaireengine.org/'
  const seedPart = liveSeed.value ? `&seed=${liveSeed.value}` : ''
  return `https://solitaireengine.org/?game=${encodeURIComponent(activeGameId.value)}${seedPart}`
})

const youtubeEmbedUrl = computed(() =>
  videoId.value ? `https://www.youtube-nocookie.com/embed/${videoId.value}?autoplay=1&rel=0` : ''
)

function variantLabel(id: string): string {
  const base = gameName.value
    .replace(/\s*\([^)]*\)\s*$/, '')
    .trim()
    .toLowerCase()
    .replace(/[^a-z0-9]+/g, '_')
  let trimmed = id
  if (base && trimmed.startsWith(base + '_')) {
    trimmed = trimmed.slice(base.length + 1)
  }
  return trimmed
    .split('_')
    .filter(Boolean)
    .map((w) => w.charAt(0).toUpperCase() + w.slice(1))
    .join(' ')
}

function selectVariant(idx: number) {
  if (idx === activeIdx.value) return
  activeIdx.value = idx
  const nextId = gameIds.value[idx]
  if (!nextId) return
  mobileMode.value = 'play'
  postSwitch(nextId, eatsFile.value)
}

function onMessage(ev: MessageEvent) {
  const msg = ev.data
  if (msg && typeof msg === 'object' && msg.type === 'sollite:state') {
    if (typeof msg.seed === 'number') liveSeed.value = msg.seed
  }
}

onMounted(() => {
  window.addEventListener('message', onMessage)
  if (typeof IntersectionObserver !== 'undefined' && embedRef.value) {
    visObserver = new IntersectionObserver(
      (entries) => {
        const visible = entries.some((e) => e.isIntersecting)
        iframeRef.value?.contentWindow?.postMessage(
          { type: 'sollite:visibility', visible },
          '*'
        )
      },
      { threshold: 0.05 }
    )
    visObserver.observe(embedRef.value)
  }
})
onBeforeUnmount(() => {
  window.removeEventListener('message', onMessage)
  visObserver?.disconnect()
  visObserver = null
})
</script>

<template>
  <section v-if="hasGame" ref="embedRef" class="sollite-embed" :aria-label="`Play ${gameName}`">
    <div class="sollite-bar">
      <div class="sollite-bar-left">
        <div v-if="gameIds.length > 1" class="sollite-tabs" role="tablist">
          <button
            v-for="(id, i) in gameIds"
            :key="id"
            type="button"
            role="tab"
            class="sollite-tab"
            :class="{ active: i === activeIdx }"
            :aria-selected="i === activeIdx"
            @click="selectVariant(i)"
          >
            {{ variantLabel(id) }}
          </button>
        </div>
        <span v-else class="sollite-kicker">
          <span class="sollite-dot" aria-hidden="true" />
          Interactive Table &middot; SolLite
        </span>
      </div>

      <div class="sollite-bar-right">
        <div v-if="videoId" class="sollite-mobile-switch" role="tablist">
          <button
            type="button"
            class="sollite-tab"
            :class="{ active: mobileMode === 'play' }"
            @click="mobileMode = 'play'"
          >
            Play
          </button>
          <button
            type="button"
            class="sollite-tab"
            :class="{ active: mobileMode === 'video' }"
            @click="mobileMode = 'video'"
          >
            Walkthrough &#9654;
          </button>
        </div>

        <a
          :href="fullEngineUrl"
          target="_blank"
          rel="noreferrer"
          class="sollite-full-link"
          :title="`Open ${gameName} in Full SolEngine (WebGPU, themes &amp; solver)`"
        >
          Full SolEngine &#8599;
        </a>
      </div>
    </div>

    <div class="sollite-stage">
      <iframe
        v-show="mobileMode === 'play'"
        ref="iframeRef"
        :src="iframeSrc"
        :title="`Play ${gameName} in SolLite`"
        class="sollite-frame"
        allow="fullscreen"
        loading="eager"
        @load="onIframeLoad"
      />
      <iframe
        v-if="videoId && mobileMode === 'video'"
        :src="youtubeEmbedUrl"
        :title="`${gameName} Walkthrough`"
        class="sollite-frame"
        frameborder="0"
        allow="accelerometer; autoplay; clipboard-write; encrypted-media; gyroscope; picture-in-picture"
        allowfullscreen
      />
    </div>
  </section>
</template>

<style scoped>
.sollite-embed {
  margin: 0 0 1.35rem;
  border-radius: 12px;
  overflow: hidden;
  border: 1px solid var(--sol-card-border, var(--vp-c-divider));
  background: var(--sol-card-bg, var(--vp-c-bg-soft));
  box-shadow: 0 8px 24px rgba(0, 0, 0, 0.14);
}

.sollite-bar {
  display: flex;
  align-items: center;
  justify-content: space-between;
  flex-wrap: wrap;
  gap: 8px;
  padding: 7px 10px;
  border-bottom: 1px solid var(--sol-card-border, var(--vp-c-divider));
  background: rgba(0, 0, 0, 0.08);
}

.sollite-bar-left,
.sollite-bar-right {
  display: flex;
  align-items: center;
  gap: 8px;
}

.sollite-kicker {
  display: inline-flex;
  align-items: center;
  gap: 7px;
  font-size: 12px;
  font-weight: 600;
  letter-spacing: 0.03em;
  color: var(--vp-c-text-2);
}

.sollite-dot {
  width: 7px;
  height: 7px;
  border-radius: 50%;
  background: #c69a47;
}

.sollite-tabs,
.sollite-mobile-switch {
  display: inline-flex;
  gap: 4px;
  padding: 2px;
  border-radius: 8px;
  background: rgba(0, 0, 0, 0.14);
}

.sollite-tab {
  appearance: none;
  border: none;
  background: transparent;
  color: var(--vp-c-text-2);
  font-size: 12px;
  font-weight: 600;
  padding: 4px 9px;
  border-radius: 6px;
  cursor: pointer;
  transition: background 0.12s ease, color 0.12s ease;
}

.sollite-tab:hover {
  color: var(--vp-c-text-1);
}

.sollite-tab.active {
  background: #7c212a;
  color: #fdf8ee;
}

.sollite-full-link {
  display: inline-flex;
  align-items: center;
  font-size: 12px;
  font-weight: 600;
  padding: 4px 10px;
  border-radius: 7px;
  border: 1px solid var(--sol-card-border, var(--vp-c-divider));
  color: var(--vp-c-text-1);
  text-decoration: none;
  transition: border-color 0.12s ease, background 0.12s ease;
}

.sollite-full-link:hover {
  border-color: #c69a47;
  background: rgba(198, 154, 71, 0.12);
}

/* On desktop (>=1280px), YouTube Walkthrough sits in the right sidebar, so hide the mobile toggle */
@media (min-width: 1280px) {
  .sollite-mobile-switch {
    display: none;
  }
}

.sollite-stage {
  position: relative;
  width: 100%;
  height: clamp(370px, 52vh, 520px);
  background: #d5c3a6;
}

.sollite-frame {
  display: block;
  width: 100%;
  height: 100%;
  border: 0;
}

@media (max-width: 640px) {
  .sollite-stage {
    height: clamp(340px, 58vh, 460px);
  }
}
</style>
