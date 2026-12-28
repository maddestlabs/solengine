import { defineAsyncComponent } from 'vue'
import DefaultTheme from 'vitepress/theme'
import type { Theme } from 'vitepress'
import Layout from './Layout.vue'
import ZoneRef from './components/ZoneRef.vue'
import GuideVideoEmbed from './components/GuideVideoEmbed.vue'
import './custom.css'

const GameLibrary = defineAsyncComponent(() => import('./components/GameLibrary.vue'))
const ApiCheatsheet = defineAsyncComponent(() => import('./components/ApiCheatsheet.vue'))
const InventorDirectory = defineAsyncComponent(() => import('./components/InventorDirectory.vue'))
const InventorProfile = defineAsyncComponent(() => import('./components/InventorProfile.vue'))
const GameLayoutIcon = defineAsyncComponent(() => import('./components/GameLayoutIcon.vue'))
const GameLayoutDiagram = defineAsyncComponent(() => import('./components/GameLayoutDiagram.vue'))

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
    app.component('GuideVideoEmbed', GuideVideoEmbed)
  }
} satisfies Theme
