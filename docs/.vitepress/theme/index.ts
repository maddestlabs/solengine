import DefaultTheme from 'vitepress/theme'
import type { Theme } from 'vitepress'
import Layout from './Layout.vue'
import GameLibrary from './components/GameLibrary.vue'
import ApiCheatsheet from './components/ApiCheatsheet.vue'
import InventorDirectory from './components/InventorDirectory.vue'
import InventorProfile from './components/InventorProfile.vue'
import GameLayoutIcon from './components/GameLayoutIcon.vue'
import GameLayoutDiagram from './components/GameLayoutDiagram.vue'
import ZoneRef from './components/ZoneRef.vue'
import './custom.css'

export default {
  extends: DefaultTheme,
  Layout,
  enhanceApp({ app }) {
    app.component('GameLibrary', GameLibrary)
    app.component('ApiCheatsheet', ApiCheatsheet)
    app.component('InventorDirectory', InventorDirectory)
    app.component('InventorProfile', InventorProfile)
    app.component('GameLayoutIcon', GameLayoutIcon)
    app.component('GameLayoutDiagram', GameLayoutDiagram)
    app.component('ZoneRef', ZoneRef)
  }
} satisfies Theme
