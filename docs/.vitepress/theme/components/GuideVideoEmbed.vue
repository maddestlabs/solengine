<script setup lang="ts">
import { computed, ref } from 'vue'

const props = withDefaults(
  defineProps<{
    videoId?: string
    title?: string
    label?: string
  }>(),
  {
    videoId: '',
    title: 'Your First 60 Seconds in SolEngine',
    label: '60-Second Walkthrough'
  }
)

const playing = ref(false)
const thumbFallback = ref(false)

const cleanId = computed(() => props.videoId.trim())
const hasVideo = computed(() => cleanId.value.length > 0)

const thumbUrl = computed(() => {
  if (!hasVideo.value) return ''
  const variant = thumbFallback.value ? 'hqdefault.jpg' : 'maxresdefault.jpg'
  return `https://img.youtube.com/vi/${cleanId.value}/${variant}`
})

const embedUrl = computed(() =>
  hasVideo.value
    ? `https://www.youtube-nocookie.com/embed/${cleanId.value}?autoplay=1&rel=0`
    : ''
)

const watchUrl = computed(() =>
  hasVideo.value ? `https://www.youtube.com/watch?v=${cleanId.value}` : ''
)

function onThumbError() {
  if (!thumbFallback.value) thumbFallback.value = true
}

function onThumbLoad(e: Event) {
  const img = e.target as HTMLImageElement | null
  if (img && img.naturalWidth <= 120 && !thumbFallback.value) {
    thumbFallback.value = true
  }
}
</script>

<template>
  <div v-if="hasVideo" class="sol-guide-video">
    <div class="sol-guide-video-header">
      <span class="sol-guide-video-label">{{ label }}</span>
      <a :href="watchUrl" target="_blank" rel="noreferrer" class="sol-guide-video-ext">
        Watch on YouTube ↗
      </a>
    </div>

    <div class="sol-guide-video-frame">
      <iframe
        v-if="playing"
        :src="embedUrl"
        :title="title"
        frameborder="0"
        allow="accelerometer; autoplay; clipboard-write; encrypted-media; gyroscope; picture-in-picture"
        allowfullscreen
        class="sol-guide-video-iframe"
      />
      <button
        v-else
        type="button"
        class="sol-guide-video-poster"
        :aria-label="`Play ${title}`"
        @click="playing = true"
      >
        <img
          :src="thumbUrl"
          :alt="`${title} thumbnail`"
          loading="lazy"
          @error="onThumbError"
          @load="onThumbLoad"
        />
        <span class="sol-guide-video-play" aria-hidden="true">
          <svg viewBox="0 0 24 24" width="28" height="28" fill="currentColor">
            <path d="M8 5.14v14l11-7-11-7z" />
          </svg>
        </span>
      </button>
    </div>
  </div>

  <div v-else class="sol-guide-poster-fallback">
    <slot />
  </div>
</template>

<style scoped>
.sol-guide-video {
  margin: 1.25rem 0 1.5rem;
  background: var(--sol-card-bg);
  border: 1px solid var(--sol-card-border);
  border-radius: 12px;
  padding: 0.75rem;
  box-shadow:
    0 8px 24px rgba(0, 0, 0, 0.22),
    inset 0 1px 0 rgba(240, 204, 92, 0.12);
}

.sol-guide-video-header {
  display: flex;
  align-items: center;
  justify-content: space-between;
  margin-bottom: 0.55rem;
}

.sol-guide-video-label {
  font-size: 0.74rem;
  font-weight: 700;
  text-transform: uppercase;
  letter-spacing: 0.09em;
  color: var(--sol-brass-bright);
}

.sol-guide-video-ext {
  font-size: 0.78rem;
  color: var(--vp-c-text-3);
  text-decoration: none;
}

.sol-guide-video-ext:hover {
  color: var(--vp-c-brand-1);
}

.sol-guide-video-frame {
  position: relative;
  width: 100%;
  aspect-ratio: 16 / 9;
  border-radius: 8px;
  overflow: hidden;
  background: #0b0907;
  border: 1px solid var(--vp-c-divider);
}

.sol-guide-video-iframe {
  position: absolute;
  inset: 0;
  width: 100%;
  height: 100%;
}

.sol-guide-video-poster {
  position: relative;
  display: block;
  width: 100%;
  height: 100%;
  padding: 0;
  border: none;
  background: transparent;
  cursor: pointer;
}

.sol-guide-video-poster img {
  width: 100%;
  height: 100%;
  object-fit: cover;
  display: block;
  transition: transform 0.24s ease, filter 0.24s ease;
}

.sol-guide-video-poster:hover img {
  transform: scale(1.03);
  filter: brightness(1.06);
}

.sol-guide-video-play {
  position: absolute;
  top: 50%;
  left: 50%;
  transform: translate(-50%, -50%);
  width: 60px;
  height: 60px;
  border-radius: 50%;
  display: flex;
  align-items: center;
  justify-content: center;
  background: linear-gradient(180deg, rgba(240, 204, 92, 0.96) 0%, rgba(199, 158, 56, 0.96) 100%);
  color: #16110b;
  box-shadow: 0 6px 22px rgba(0, 0, 0, 0.55);
  transition: transform 0.16s ease;
}

.sol-guide-video-poster:hover .sol-guide-video-play {
  transform: translate(-50%, -50%) scale(1.08);
}

.sol-guide-poster-fallback {
  margin: 1.25rem 0 1.5rem;
}

.sol-guide-poster-fallback :deep(img) {
  border-radius: 10px;
  border: 1px solid var(--sol-card-border);
}
</style>
