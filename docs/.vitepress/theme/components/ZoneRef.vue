<script setup lang="ts">
import { computed } from 'vue'
import { highlightedZoneIndices, parseZoneSpec } from '../data/layoutHighlight'

const props = defineProps<{
  z?: string | number
  zones?: string | number
}>()

const indices = computed(() => parseZoneSpec(props.zones ?? props.z))
const isActive = computed(
  () =>
    indices.value.length > 0 &&
    indices.value.some((idx) => highlightedZoneIndices.value.includes(idx))
)

function highlight() {
  highlightedZoneIndices.value = indices.value
}

function clear() {
  highlightedZoneIndices.value = []
}

function focusDiagram() {
  highlightedZoneIndices.value = indices.value
  const el = document.querySelector('.gld-card')
  if (el) {
    const rect = el.getBoundingClientRect()
    if (rect.top < 0 || rect.bottom > window.innerHeight) {
      el.scrollIntoView({ behavior: 'smooth', block: 'center' })
    }
  }
}
</script>

<template>
  <button
    type="button"
    class="zone-ref"
    :class="{ active: isActive }"
    @mouseenter="highlight"
    @mouseleave="clear"
    @focus="highlight"
    @blur="clear"
    @click="focusDiagram"
  >
    <slot />
  </button>
</template>

<style scoped>
.zone-ref {
  display: inline;
  padding: 0.05rem 0.36rem;
  margin: 0 0.05rem;
  border-radius: 5px;
  border: 1px solid var(--vp-c-divider);
  background: var(--vp-c-bg-soft);
  color: var(--vp-c-brand-1);
  font: inherit;
  font-weight: 600;
  cursor: pointer;
  transition: border-color 0.12s ease, background-color 0.12s ease;
}
.zone-ref:hover,
.zone-ref:focus-visible,
.zone-ref.active {
  border-color: var(--vp-c-brand-1);
  background: var(--vp-c-brand-soft);
  outline: none;
}
</style>
