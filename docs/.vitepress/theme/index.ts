import DefaultTheme from 'vitepress/theme'
import type { Theme } from 'vitepress'
import Layout from './Layout.vue'
import GameLibrary from './components/GameLibrary.vue'
import ApiCheatsheet from './components/ApiCheatsheet.vue'
import './custom.css'

export default {
  extends: DefaultTheme,
  Layout,
  enhanceApp({ app }) {
    app.component('GameLibrary', GameLibrary)
    app.component('ApiCheatsheet', ApiCheatsheet)
  }
} satisfies Theme
