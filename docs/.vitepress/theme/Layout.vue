<script setup lang="ts">
import { computed, defineAsyncComponent } from 'vue'
import { useData } from 'vitepress'
import DefaultTheme from 'vitepress/theme'
import GameVideoCard from './components/GameVideoCard.vue'
import SolLiteEmbed from './components/SolLiteEmbed.vue'

const GameExternalSources = defineAsyncComponent(
  () => import('./components/GameExternalSources.vue')
)
const GameRelatedGames = defineAsyncComponent(
  () => import('./components/GameRelatedGames.vue')
)

const { Layout } = DefaultTheme
const { frontmatter } = useData()

const hasGameId = computed(() => {
  const id = frontmatter.value?.id
  if (Array.isArray(id)) return id.length > 0
  return typeof id === 'string' && id.trim().length > 0
})
</script>

<template>
  <Layout>
    <template #aside-outline-before>
      <GameVideoCard placement="aside" />
    </template>
    <template #doc-before>
      <SolLiteEmbed />
    </template>
    <template #doc-footer-before>
      <GameRelatedGames v-if="hasGameId" />
      <GameExternalSources v-if="hasGameId" />
    </template>
  </Layout>
</template>
