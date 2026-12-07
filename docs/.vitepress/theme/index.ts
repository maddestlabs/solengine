import DefaultTheme from 'vitepress/theme'
import type { Theme } from 'vitepress'
import GameLibrary from './components/GameLibrary.vue'
import ApiCheatsheet from './components/ApiCheatsheet.vue'
import './custom.css'

export default {
  extends: DefaultTheme,
  enhanceApp({ app }) {
    app.component('GameLibrary', GameLibrary)
    app.component('ApiCheatsheet', ApiCheatsheet)
  }
} satisfies Theme
