import DefaultTheme from 'vitepress/theme'
import type { Theme } from 'vitepress'
import Layout from './Layout.vue'
import GameLibrary from './components/GameLibrary.vue'
import ApiCheatsheet from './components/ApiCheatsheet.vue'
import InventorDirectory from './components/InventorDirectory.vue'
import InventorProfile from './components/InventorProfile.vue'
import './custom.css'

export default {
  extends: DefaultTheme,
  Layout,
  enhanceApp({ app }) {
    app.component('GameLibrary', GameLibrary)
    app.component('ApiCheatsheet', ApiCheatsheet)
    app.component('InventorDirectory', InventorDirectory)
    app.component('InventorProfile', InventorProfile)
  }
} satisfies Theme
