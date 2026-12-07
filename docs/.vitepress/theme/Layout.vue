<script setup lang="ts">
import DefaultTheme from 'vitepress/theme'
import GameVideoCard from './components/GameVideoCard.vue'

const { Layout } = DefaultTheme
</script>

<template>
  <Layout>
    <template #aside-outline-before>
      <GameVideoCard placement="aside" />
    </template>
    <template #doc-before>
      <GameVideoCard placement="top" />
    </template>
  </Layout>
</template>
