<script setup lang="ts">
import { computed, ref, watch } from 'vue'
import { useData, useRoute } from 'vitepress'

const props = defineProps<{
  placement: 'aside' | 'top'
}>()

const { frontmatter } = useData()
const route = useRoute()
const playing = ref(false)
const thumbFallback = ref(false)

watch(
  () => route.path,
  () => {
    playing.value = false
    thumbFallback.value = false
  }
)

const videoId = computed<string | null>(() => {
  const v = frontmatter.value?.video
  return typeof v === 'string' && v.trim().length > 0 ? v.trim() : null
})

const gameName = computed<string>(() => {
  return (frontmatter.value?.name as string) || 'Game'
})

const primaryGameId = computed<string | null>(() => {
  const id = frontmatter.value?.id
  if (Array.isArray(id) && id.length > 0 && typeof id[0] === 'string') return id[0]
  if (typeof id === 'string' && id.trim().length > 0) return id.trim()
  return null
})

const thumbUrl = computed(() => {
  if (!videoId.value) return ''
  const variant = thumbFallback.value ? 'hqdefault.jpg' : 'maxresdefault.jpg'
  return `https://img.youtube.com/vi/${videoId.value}/${variant}`
})

function onThumbError() {
  if (!thumbFallback.value) {
    thumbFallback.value = true
  }
}

function onThumbLoad(e: Event) {
  const img = e.target as HTMLImageElement | null
  if (img && img.naturalWidth <= 120 && !thumbFallback.value) {
    thumbFallback.value = true
  }
}

const embedUrl = computed(() =>
  videoId.value
    ? `https://www.youtube-nocookie.com/embed/${videoId.value}?autoplay=1&rel=0`
    : ''
)

const watchUrl = computed(() =>
  videoId.value ? `https://www.youtube.com/watch?v=${videoId.value}` : ''
)

const playUrl = computed(() =>
  primaryGameId.value ? `https://solitaireengine.org/?game=${primaryGameId.value}` : 'https://solitaireengine.org/'
)
</script>

<template>
  <div
    v-if="videoId"
    class="sol-video-card"
    :class="props.placement === 'aside' ? 'sol-video-aside' : 'sol-video-top'"
  >
    <div class="sol-video-header">
      <span class="sol-video-label">Walkthrough</span>
      <a :href="watchUrl" target="_blank" rel="noreferrer" class="sol-video-ext">
        YouTube ↗
      </a>
    </div>

    <div class="sol-video-frame">
      <iframe
        v-if="playing"
        :src="embedUrl"
        :title="`${gameName} Walkthrough`"
        frameborder="0"
        allow="accelerometer; autoplay; clipboard-write; encrypted-media; gyroscope; picture-in-picture"
        allowfullscreen
        class="sol-video-iframe"
      />
      <button
        v-else
        type="button"
        class="sol-video-poster"
        :aria-label="`Play ${gameName} walkthrough video`"
        @click="playing = true"
      >
        <img :src="thumbUrl" :alt="`${gameName} Walkthrough Thumbnail`" loading="lazy" @error="onThumbError" @load="onThumbLoad" />
        <span class="sol-video-play-btn" aria-hidden="true">
          <svg viewBox="0 0 24 24" width="22" height="22" fill="currentColor">
            <path d="M8 5.14v14l11-7-11-7z" />
          </svg>
        </span>
      </button>
    </div>

    <a :href="playUrl" target="_blank" rel="noreferrer" class="sol-video-play-game">
      Play {{ gameName }} ↗
    </a>
  </div>
</template>

<style scoped>
.sol-video-card {
  background: var(--sol-card-bg);
  border: 1px solid var(--sol-card-border);
  border-radius: 10px;
  padding: 0.65rem;
  box-shadow:
    0 6px 18px rgba(0, 0, 0, 0.22),
    inset 0 1px 0 rgba(240, 204, 92, 0.12);
}

.sol-video-aside {
  margin-bottom: 1.1rem;
}

.sol-video-top {
  margin-bottom: 1.25rem;
  max-width: 440px;
}

/* Hide the top-of-page copy whenever VitePress displays the right "On this page" sidebar */
@media (min-width: 1280px) {
  .sol-video-top {
    display: none;
  }
}

.sol-video-header {
  display: flex;
  align-items: center;
  justify-content: space-between;
  margin-bottom: 0.45rem;
}

.sol-video-label {
  font-size: 0.7rem;
  font-weight: 700;
  text-transform: uppercase;
  letter-spacing: 0.09em;
  color: var(--sol-brass-bright);
}

.sol-video-ext {
  font-size: 0.72rem;
  color: var(--vp-c-text-3);
  text-decoration: none;
}

.sol-video-ext:hover {
  color: var(--vp-c-brand-1);
}

.sol-video-frame {
  position: relative;
  width: 100%;
  aspect-ratio: 16 / 9;
  border-radius: 6px;
  overflow: hidden;
  background: #0b0907;
  border: 1px solid var(--vp-c-divider);
}

.sol-video-iframe {
  position: absolute;
  inset: 0;
  width: 100%;
  height: 100%;
}

.sol-video-poster {
  position: relative;
  display: block;
  width: 100%;
  height: 100%;
  padding: 0;
  border: none;
  background: transparent;
  cursor: pointer;
}

.sol-video-poster img {
  width: 100%;
  height: 100%;
  object-fit: cover;
  display: block;
  transition: transform 0.22s ease, filter 0.22s ease;
}

.sol-video-poster:hover img {
  transform: scale(1.04);
  filter: brightness(1.08);
}

.sol-video-play-btn {
  position: absolute;
  top: 50%;
  left: 50%;
  transform: translate(-50%, -50%);
  width: 44px;
  height: 44px;
  border-radius: 50%;
  display: flex;
  align-items: center;
  justify-content: center;
  background: linear-gradient(180deg, rgba(240, 204, 92, 0.95) 0%, rgba(199, 158, 56, 0.95) 100%);
  color: #16110b;
  box-shadow: 0 4px 16px rgba(0, 0, 0, 0.55);
  transition: transform 0.16s ease;
}

.sol-video-poster:hover .sol-video-play-btn {
  transform: translate(-50%, -50%) scale(1.08);
}

.sol-video-play-game {
  display: flex;
  align-items: center;
  justify-content: center;
  margin-top: 0.55rem;
  padding: 0.36rem 0.65rem;
  border-radius: 6px;
  font-size: 0.78rem;
  font-weight: 700;
  text-decoration: none !important;
  background: linear-gradient(180deg, var(--sol-brass-bright) 0%, var(--sol-brass-mid) 100%);
  color: #16110b !important;
  border: 1px solid var(--sol-brass-mid);
  box-shadow: inset 0 1px 0 rgba(255, 250, 224, 0.4);
  transition: filter 0.15s ease;
}

.sol-video-play-game:hover {
  filter: brightness(1.08);
}
</style>
