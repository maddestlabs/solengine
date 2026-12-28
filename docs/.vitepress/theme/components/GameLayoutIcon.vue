<script setup lang="ts">
import { computed } from 'vue'
import { withBase } from 'vitepress'
import { data as layoutIcons } from '../data/layoutIcons.data'

const props = withDefaults(
  defineProps<{
    gameId: string
    size?: 'sm' | 'md' | 'lg'
  }>(),
  {
    size: 'md'
  }
)

const spriteBase = withBase(`/layout-sprite.svg?v=${layoutIcons.hash}`)
const symbolHref = computed(() => {
  const id = layoutIcons.map[props.gameId]
  return id ? `${spriteBase}#${id}` : null
})
</script>

<template>
  <svg
    v-if="symbolHref"
    class="sol-layout-icon"
    :class="`sol-layout-icon--${size}`"
    viewBox="0 0 64 46"
    aria-hidden="true"
    focusable="false"
  >
    <use :href="symbolHref" />
  </svg>
</template>

<style scoped>
.sol-layout-icon {
  display: block;
  flex-shrink: 0;
  border-radius: 5px;
  transition: filter 0.18s ease, transform 0.18s ease;
}

.sol-layout-icon--sm {
  width: 42px;
  height: 30px;
}

.sol-layout-icon--md {
  width: 56px;
  height: 40px;
}

.sol-layout-icon--lg {
  width: 80px;
  height: 58px;
}
</style>
