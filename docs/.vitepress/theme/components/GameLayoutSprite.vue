<script setup lang="ts">
import { data as layoutIcons } from '../data/layoutIcons.data'

const BADGE_SIZE = 13
const BADGE_X = 64 - BADGE_SIZE - 2
const BADGE_Y = 46 - BADGE_SIZE - 2
const BADGE_CX = BADGE_X + BADGE_SIZE / 2
const BADGE_CY = BADGE_Y + BADGE_SIZE / 2 + 0.4

function badgeColor(kind: 'g' | 'v' | 'r'): string {
  if (kind === 'v') return 'var(--sol-lay-badge-green, #73eb8c)'
  if (kind === 'r') return 'var(--sol-lay-badge-red, #f07a6b)'
  return 'var(--sol-lay-accent, #f0cc5c)'
}
</script>

<template>
  <svg
    class="sol-layout-sprite"
    width="0"
    height="0"
    aria-hidden="true"
    focusable="false"
  >
    <defs>
      <symbol
        v-for="sym in layoutIcons.symbols"
        :key="sym.id"
        :id="sym.id"
        viewBox="0 0 64 46"
      >
        <rect
          x="0.75"
          y="0.75"
          width="62.5"
          height="44.5"
          rx="5"
          fill="var(--sol-lay-felt, #0d2117)"
          stroke="var(--sol-lay-border, rgba(199, 158, 56, 0.45))"
          stroke-width="1.2"
        />
        <path
          v-if="sym.d"
          :d="sym.d"
          fill="var(--sol-lay-down, #8f7752)"
        />
        <path
          v-if="sym.c"
          :d="sym.c"
          fill="none"
          stroke="var(--sol-lay-fc, rgba(199, 158, 56, 0.72))"
          stroke-width="1"
          stroke-linejoin="round"
        />
        <path
          v-if="sym.f"
          :d="sym.f"
          fill="var(--sol-lay-fnd-fill, #3c3422)"
          stroke="var(--sol-lay-accent, #f0cc5c)"
          stroke-width="1"
          stroke-linejoin="round"
        />
        <path
          v-for="(layerPath, idx) in sym.u"
          :key="idx"
          :d="layerPath"
          fill="var(--sol-lay-up, #f0e8d9)"
          stroke="var(--sol-lay-up-stroke, rgba(38, 30, 22, 0.62))"
          stroke-width="0.7"
          stroke-linejoin="round"
        />
        <g v-if="sym.b">
          <rect
            :x="BADGE_X"
            :y="BADGE_Y"
            :width="BADGE_SIZE"
            :height="BADGE_SIZE"
            rx="5.2"
            fill="#100e0c"
            fill-opacity="0.94"
            :stroke="badgeColor(sym.b.k)"
            stroke-width="1"
          />
          <text
            :x="BADGE_CX"
            :y="BADGE_CY"
            text-anchor="middle"
            dominant-baseline="central"
            :fill="badgeColor(sym.b.k)"
            font-size="8.8"
            font-weight="700"
            font-family="var(--vp-font-family-mono, monospace)"
          >
            {{ sym.b.t }}
          </text>
        </g>
      </symbol>
    </defs>
  </svg>
</template>

<style scoped>
.sol-layout-sprite {
  position: absolute;
  width: 0;
  height: 0;
  overflow: hidden;
  pointer-events: none;
}
</style>
