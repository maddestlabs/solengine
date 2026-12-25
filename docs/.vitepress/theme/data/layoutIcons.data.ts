import crypto from 'node:crypto'
import fs from 'node:fs'
import path from 'node:path'
import { fileURLToPath } from 'node:url'
import { defineLoader } from 'vitepress'

export interface LayoutIconBadge {
  t: string
  k: 'g' | 'v' | 'r'
}

export interface LayoutIconSymbol {
  id: string
  u: string[]
  d: string
  f: string
  c: string
  b?: LayoutIconBadge
}

export interface LayoutIconsData {
  hash: string
  map: Record<string, string>
}

interface ManifestGame {
  id: string
  layout?: string
  layout_cl1?: string
  stock_deal_mode?: string
  stock_deal_count?: number
  suit_count?: number
  decks?: number
  tableaus?: number
  foundations?: number
  freecells?: number
  grid_cols?: number
  tableau_all_face_up?: boolean
  tableau_deal_counts?: number[]
}

declare const data: LayoutIconsData
export { data }

// Canonical viewBox dimensions (matches SolEngine's ~1.39 aspect ratio for layout badges)
const VB_W = 64
const VB_H = 46

function clamp(v: number, lo: number, hi: number): number {
  return Math.max(lo, Math.min(hi, v))
}

function n(v: number): string {
  const r = Math.round(v * 10) / 10
  return Number.isInteger(r) ? String(r) : r.toFixed(1)
}

/**
 * Append a compact rectangle subpath (clockwise) to a merged SVG path string.
 * Corners are softened via stroke-linejoin="round" on the rendered <path> layers,
 * keeping the serialized sprite ~7x smaller than explicit arc commands.
 */
function rectPath(x: number, y: number, w: number, h: number): string {
  return `M${n(x)} ${n(y)}h${n(w)}v${n(h)}h${n(-w)}Z`
}

function rotRectPath(cx: number, cy: number, w: number, h: number, rotDeg: number): string {
  const rad = (rotDeg * Math.PI) / 180
  const c = Math.cos(rad)
  const s = Math.sin(rad)
  const hw = w * 0.5
  const hh = h * 0.5
  const x0 = cx + (-hw * c + hh * s), y0 = cy + (-hw * s - hh * c)
  const x1 = cx + (hw * c + hh * s), y1 = cy + (hw * s - hh * c)
  const x2 = cx + (hw * c - hh * s), y2 = cy + (hw * s + hh * c)
  const x3 = cx + (-hw * c - hh * s), y3 = cy + (-hw * s + hh * c)
  return `M${n(x0)} ${n(y0)}L${n(x1)} ${n(y1)}L${n(x2)} ${n(y2)}L${n(x3)} ${n(y3)}Z`
}

interface Cl1Pile {
  role?: string
  x: number
  y: number
  rot?: number
  z?: number
  fan?: [number, number]
}

interface Cl1Doc {
  card_aspect?: number
  piles?: Cl1Pile[]
}

function decodeCl1(code: string): Cl1Doc | null {
  if (!code || !code.startsWith('CL1:')) return null
  try {
    const b64 = code.slice(4).replace(/-/g, '+').replace(/_/g, '/')
    const pad = b64.length % 4 === 0 ? '' : '='.repeat(4 - (b64.length % 4))
    return JSON.parse(Buffer.from(b64 + pad, 'base64').toString('utf-8')) as Cl1Doc
  } catch {
    return null
  }
}

function resolveBadge(g: ManifestGame): LayoutIconBadge | undefined {
  if (g.id.includes('vegas')) {
    return { t: '$', k: 'v' }
  }
  if (g.stock_deal_mode === 'waste_draw_3' || g.stock_deal_count === 3) {
    return { t: '3', k: 'g' }
  }
  if (g.suit_count === 1) {
    return { t: '1', k: 'g' }
  }
  if (g.suit_count === 2) {
    return { t: '2', k: 'r' }
  }
  if ((g.decks ?? 1) >= 2) {
    return { t: '2', k: 'g' }
  }
  return undefined
}

/**
 * Direct TypeScript port of vector_icon::drawGameLayoutIcon (detailed = true, drawFrame = true)
 * from src/ui/vector_icon_renderer.cpp. Merges all mini-cards into 4 SVG <path> layers.
 */
function buildLayoutGeometry(g: ManifestGame): Omit<LayoutIconSymbol, 'id'> {
  const w = VB_W
  const h = VB_H
  const detailed = true

  const padX = Math.max(2.0, w * 0.09)
  const padY = Math.max(2.0, h * 0.1)
  const ix = padX
  const iy = padY
  const iw = Math.max(4.0, w - padX * 2.0)
  const ih = Math.max(4.0, h - padY * 2.0)

  const upLayers: string[][] = []
  const downParts: string[] = []
  const fndParts: string[] = []
  const fcParts: string[] = []

  const drawMiniCard = (
    cx: number,
    cy: number,
    cw: number,
    ch: number,
    faceUp: boolean,
    isFoundation: boolean,
    layer = 0
  ) => {
    const seg = rectPath(cx, cy, cw, ch)
    if (isFoundation) {
      fndParts.push(seg)
    } else if (faceUp) {
      while (upLayers.length <= layer) upLayers.push([])
      upLayers[layer].push(seg)
    } else {
      downParts.push(seg)
    }
  }

  const lay = g.layout ?? 'columns'
  const stockDealMode = g.stock_deal_mode ?? ''
  const hasStock = stockDealMode !== 'none' && stockDealMode !== ''
  const foundations = g.foundations ?? 0
  const freecells = g.freecells ?? 0
  const tableaus = g.tableaus ?? 0
  const gridCols = g.grid_cols ?? 0
  const tableauAllFaceUp = Boolean(g.tableau_all_face_up)
  const tableauDealCounts = Array.isArray(g.tableau_deal_counts) ? g.tableau_deal_counts : []
  const badge = resolveBadge(g)

  const finish = (): Omit<LayoutIconSymbol, 'id'> => ({
    u: upLayers.map((parts) => parts.join('')).filter(Boolean),
    d: downParts.join(''),
    f: fndParts.join(''),
    c: fcParts.join(''),
    ...(badge ? { b: badge } : {})
  })

  // Data-driven `card-layout/1` (CL1:) icon generation — single source of truth from on_layout()
  if (g.layout_cl1) {
    const clDoc = decodeCl1(g.layout_cl1)
    const piles = clDoc?.piles
    if (piles && piles.length > 0) {
      const aspect = clDoc.card_aspect && clDoc.card_aspect > 0.4 && clDoc.card_aspect < 3.0 ? clDoc.card_aspect : 1.4
      const sorted = [...piles].sort((a, b) => (a.z ?? 0) - (b.z ?? 0))
      let minX = Infinity, maxX = -Infinity, minY = Infinity, maxY = -Infinity
      for (const p of sorted) {
        const rad = ((p.rot ?? 0) * Math.PI) / 180
        const ca = Math.abs(Math.cos(rad))
        const sa = Math.abs(Math.sin(rad))
        const hw = 0.5 * ca + 0.5 * aspect * sa
        const hh = 0.5 * sa + 0.5 * aspect * ca
        minX = Math.min(minX, p.x - hw)
        maxX = Math.max(maxX, p.x + hw)
        minY = Math.min(minY, p.y - hh)
        maxY = Math.max(maxY, p.y + hh)
      }
      const spanW = Math.max(1.0, maxX - minX)
      const spanH = Math.max(aspect, maxY - minY)
      const cw = clamp(Math.min(iw / spanW, ih / spanH), 2.0, 9.5)
      const ch = cw * aspect
      const ox = ix + (iw - spanW * cw) * 0.5 - minX * cw
      const oy = iy + (ih - spanH * cw) * 0.5 - minY * cw

      const emitPile = (cx: number, cy: number, rot: number, role: string, layer: number) => {
        const seg = Math.abs(rot) > 0.5 ? rotRectPath(cx, cy, cw, ch, rot) : rectPath(cx - cw * 0.5, cy - ch * 0.5, cw, ch)
        if (role === 'foundation') {
          fndParts.push(seg)
        } else if (role === 'reserve' || role === 'freecell') {
          fcParts.push(seg)
        } else if (role === 'stock') {
          downParts.push(seg)
        } else {
          while (upLayers.length <= layer) upLayers.push([])
          upLayers[layer].push(seg)
        }
      }

      for (const p of sorted) {
        const role = p.role ?? 'tableau'
        const rot = p.rot ?? 0
        const cx = ox + p.x * cw
        const cy = oy + p.y * cw
        emitPile(cx, cy, rot, role, 0)
        if (p.fan && (Math.abs(p.fan[0]) > 0.05 || Math.abs(p.fan[1]) > 0.05)) {
          emitPile(cx + p.fan[0] * cw * 0.55, cy + p.fan[1] * cw * 0.55, rot, role, 1)
        }
      }
      return finish()
    }
  }

  if (lay === 'pyramid') {
    const rows = detailed ? 5 : 4
    const pyH = ih * 0.74
    const cw = clamp(iw / (rows + 1.5), 2.8, detailed ? 10.0 : 5.2)
    const ch = clamp((pyH / rows) * 1.35, 3.2, detailed ? 13.0 : 6.2)
    const stepY = (pyH - ch) / Math.max(1, rows - 1)
    for (let row = 0; row < rows; row++) {
      const rowW = (row + 1) * cw + row * (cw * 0.22)
      const rx0 = ix + (iw - rowW) * 0.5
      const ry = iy + row * stepY
      for (let c = 0; c <= row; c++) {
        drawMiniCard(rx0 + c * (cw * 1.22), ry, cw, ch, true, false, row)
      }
    }
    const by = iy + ih - ch * 0.85
    drawMiniCard(ix, by, cw, ch * 0.85, false, false)
    drawMiniCard(ix + cw + 2.0, by, cw, ch * 0.85, true, false)
    drawMiniCard(ix + iw - cw, by, cw, ch * 0.85, false, true)
    return finish()
  }

  if (lay === 'tripeaks') {
    const cw = clamp(iw / 9.2, 2.4, detailed ? 8.5 : 4.2)
    const ch = clamp(ih * 0.28, 3.2, detailed ? 11.0 : 5.6)
    const peakSpan = iw / 3.0
    const topY = iy
    const midY = iy + ch * 0.52
    const botY = iy + ch * 1.04
    for (let p = 0; p < 3; p++) {
      const pcx = ix + peakSpan * (p + 0.5)
      drawMiniCard(pcx - cw * 0.5, topY, cw, ch, false, false)
      drawMiniCard(pcx - cw * 1.05, midY, cw, ch, false, false)
      drawMiniCard(pcx + cw * 0.05, midY, cw, ch, false, false)
    }
    const baseCnt = detailed ? 9 : 7
    const baseGap = (iw - baseCnt * cw) / Math.max(1, baseCnt - 1)
    for (let i = 0; i < baseCnt; i++) {
      drawMiniCard(ix + i * (cw + baseGap), botY, cw, ch, true, false)
    }
    const fy = iy + ih - ch
    drawMiniCard(ix + iw * 0.34 - cw * 0.5, fy, cw, ch, false, false)
    drawMiniCard(ix + iw * 0.6 - cw * 0.5, fy, cw, ch, false, true)
    return finish()
  }

  if (g.id === 'archway' || g.id === 'relaxed_archway' || g.id === 'lady_of_the_manor') {
    const isLotm = g.id === 'lady_of_the_manor'
    const rcx = ix + iw * 0.5
    const rcy = iy + ih * 0.54
    const rx = iw * 0.41
    const ry = ih * 0.42
    const cw = clamp(iw * 0.11, 2.2, detailed ? 6.8 : 3.8)
    const ch = clamp(ih * 0.18, 2.8, detailed ? 8.8 : 4.8)
    const archCount = detailed ? 9 : 7
    for (let i = 0; i < archCount; i++) {
      const ang = -Math.PI + Math.PI * (i / (archCount - 1))
      const px = rcx + Math.cos(ang) * rx - cw * 0.5
      const py = rcy + Math.sin(ang) * ry - ch * 0.5
      drawMiniCard(px, py, cw, ch, true, false)
    }
    const tGap = Math.max(1.0, cw * 0.25)
    const tabW = 4.0 * cw + 3.0 * tGap
    const tabX0 = rcx - tabW * 0.5
    const tabY0 = iy + ih * 0.36
    const layers = detailed ? 4 : 2
    const stepY = Math.max(1.6, (iy + ih - ch - tabY0) / Math.max(1, layers - 1))
    for (let c = 0; c < 4; c++) {
      const tx = tabX0 + c * (cw + tGap)
      for (let k = 0; k < layers; k++) {
        const faceUp = !isLotm || k === layers - 1
        drawMiniCard(tx, tabY0 + k * stepY, cw, ch, faceUp, false, k)
      }
    }
    const fw = Math.max(2.0, cw * 0.88)
    const fh = Math.max(2.4, ch * 0.88)
    const fGap = Math.max(0.8, fw * 0.22)
    const fyBot = iy + ih - fh
    const fyTop = fyBot - fh - fGap
    const leftX = ix
    const rightX = ix + iw - (detailed ? 2.0 * fw + fGap : fw)
    drawMiniCard(leftX, fyTop, fw, fh, false, true)
    drawMiniCard(leftX, fyBot, fw, fh, false, true)
    drawMiniCard(rightX, fyTop, fw, fh, false, true)
    drawMiniCard(rightX, fyBot, fw, fh, false, true)
    if (detailed) {
      drawMiniCard(leftX + fw + fGap, fyTop, fw, fh, false, true)
      drawMiniCard(leftX + fw + fGap, fyBot, fw, fh, false, true)
      drawMiniCard(rightX + fw + fGap, fyTop, fw, fh, false, true)
      drawMiniCard(rightX + fw + fGap, fyBot, fw, fh, false, true)
    }
    return finish()
  }

  if (lay === 'radial_clock') {
    const rcx = ix + iw * 0.5
    const rcy = iy + ih * 0.5
    const rx = iw * 0.4
    const ry = ih * 0.39
    const cw = clamp(iw * 0.13, 2.4, detailed ? 7.5 : 4.2)
    const ch = clamp(ih * 0.21, 3.0, detailed ? 9.5 : 5.2)
    const spokeCount = detailed ? 12 : 8
    for (let i = 0; i < spokeCount; i++) {
      const ang = Math.PI * 2 * (i / spokeCount) - Math.PI * 0.5
      const px = rcx + Math.cos(ang) * rx - cw * 0.5
      const py = rcy + Math.sin(ang) * ry - ch * 0.5
      drawMiniCard(px, py, cw, ch, i % 2 === 0, false)
    }
    drawMiniCard(rcx - cw * 0.55, rcy - ch * 0.55, cw * 1.1, ch * 1.1, false, true)
    return finish()
  }

  if (lay === 'canfield') {
    const cw = clamp(iw / 6.2, 3.0, detailed ? 9.5 : 5.2)
    const ch = clamp(ih * 0.3, 3.8, detailed ? 12.5 : 6.5)
    drawMiniCard(ix, iy + ch * 0.35, cw, ch, true, false)
    drawMiniCard(ix, iy + ih - ch, cw, ch, false, false)
    const rightX = ix + cw + Math.max(2.5, iw * 0.08)
    const rightW = Math.max(8.0, ix + iw - rightX)
    const stepX = (rightW - cw) / 3.0
    for (let i = 0; i < 4; i++) {
      const cx = rightX + i * stepX
      drawMiniCard(cx, iy, cw, ch * 0.85, false, true)
      drawMiniCard(cx, iy + ch + 2.0, cw, ch, true, false, 0)
      if (detailed) {
        drawMiniCard(cx, iy + ch + 2.0 + ch * 0.35, cw, ch, true, false, 1)
      }
    }
    return finish()
  }

  if (lay === 'fan_grid') {
    const cols = detailed ? 4 : 3
    const rows = detailed ? 3 : 2
    const topH = foundations > 0 ? ih * 0.25 : 0.0
    if (foundations > 0) {
      const fCnt = Math.min(foundations, 4)
      const fw = clamp(iw / 6.0, 2.8, detailed ? 8.0 : 4.5)
      const fh = Math.max(3.0, topH - 2.0)
      const fStart = ix + iw - fCnt * (fw + 1.5)
      for (let i = 0; i < fCnt; i++) {
        drawMiniCard(fStart + i * (fw + 1.5), iy, fw, fh, false, true)
      }
    }
    const gy = iy + topH + (topH > 0 ? 2.0 : 0.0)
    const gh = Math.max(6.0, ih - topH - 2.0)
    const cellW = iw / cols
    const cellH = gh / rows
    const cw = clamp(cellW * 0.5, 2.4, detailed ? 8.0 : 4.2)
    const ch = clamp(cellH * 0.78, 3.0, detailed ? 10.5 : 5.2)
    for (let rIdx = 0; rIdx < rows; rIdx++) {
      for (let cIdx = 0; cIdx < cols; cIdx++) {
        const fx = ix + cIdx * cellW + 1.0
        const fy = gy + rIdx * cellH + (cellH - ch) * 0.5
        drawMiniCard(fx, fy, cw, ch, true, false, 0)
        drawMiniCard(fx + cw * 0.38, fy, cw, ch, true, false, 1)
        if (detailed) drawMiniCard(fx + cw * 0.76, fy, cw, ch, true, false, 2)
      }
    }
    return finish()
  }

  if (lay === 'grid' || lay === 'scatter' || lay === 'sandbox') {
    const cols = clamp(gridCols > 0 ? gridCols : 4, 3, detailed ? 7 : 5)
    const rows = tableaus > 0 && tableaus <= 8 ? 2 : 3
    const topH = foundations > 0 && foundations <= 8 ? ih * 0.24 : 0.0
    if (topH > 0) {
      const fCnt = Math.min(foundations, 4)
      const fw = clamp(iw / 6.5, 2.6, detailed ? 8.0 : 4.4)
      const fh = Math.max(2.8, topH - 1.5)
      if (hasStock) drawMiniCard(ix, iy, fw, fh, false, false)
      const fx0 = ix + iw - fCnt * (fw + 1.4)
      for (let i = 0; i < fCnt; i++) {
        drawMiniCard(fx0 + i * (fw + 1.4), iy, fw, fh, false, true)
      }
    }
    const gy = iy + topH + (topH > 0 ? 2.0 : 0.0)
    const gh = Math.max(6.0, ih - topH - 2.0)
    const gapX = Math.max(1.2, iw * 0.04)
    const gapY = Math.max(1.2, gh * 0.08)
    const cw = Math.max(2.2, (iw - gapX * (cols - 1)) / cols)
    const ch = Math.max(2.6, (gh - gapY * (rows - 1)) / rows)
    for (let rIdx = 0; rIdx < rows; rIdx++) {
      for (let cIdx = 0; cIdx < cols; cIdx++) {
        const jitter = lay === 'scatter' || lay === 'sandbox' ? ((rIdx + cIdx) % 2 === 0 ? 1.2 : -1.0) : 0.0
        const cx = ix + cIdx * (cw + gapX) + jitter * 0.5
        const cy = gy + rIdx * (ch + gapY) + jitter * 0.4
        const faceUp = tableauAllFaceUp || (rIdx + cIdx) % 3 !== 0
        drawMiniCard(cx, cy, cw, ch, faceUp, false)
      }
    }
    return finish()
  }

  // Default: "columns" (Klondike, FreeCell, Spider, Golf, Yukon, Forty Thieves, Scoundrel, etc.)
  const numCols = clamp(tableaus > 0 ? tableaus : 7, 3, detailed ? 10 : 8)
  const hasTopBar = hasStock || foundations > 0 || freecells > 0
  const topBarH = hasTopBar ? clamp(ih * 0.27, 4.0, detailed ? 13.0 : 6.5) : 0.0

  const gapX = Math.max(1.0, iw * (numCols >= 8 ? 0.025 : 0.045))
  const colW = Math.max(2.2, (iw - gapX * (numCols - 1)) / numCols)
  const miniH = clamp(colW * 1.25, 3.0, detailed ? 11.5 : 5.8)

  if (hasTopBar) {
    const topCardW = Math.min(colW, detailed ? 9.5 : 4.8)
    const topCardH = Math.min(topBarH, topCardW * 1.25)
    let leftCursor = ix
    if (hasStock) {
      drawMiniCard(leftCursor, iy, topCardW, topCardH, false, false)
      leftCursor += topCardW + 1.5
      if (stockDealMode === 'waste_draw_1' || stockDealMode === 'waste_draw_3') {
        drawMiniCard(leftCursor, iy, topCardW, topCardH, true, false)
        leftCursor += topCardW + 1.5
      }
    }
    if (freecells > 0) {
      const fc = Math.min(freecells, 4)
      for (let i = 0; i < fc; i++) {
        fcParts.push(rectPath(leftCursor, iy, topCardW, topCardH))
        leftCursor += topCardW + 1.2
      }
    }
    if (foundations > 0) {
      const fCnt = Math.min(foundations, detailed ? 6 : 4)
      let fx = ix + iw - topCardW
      for (let i = 0; i < fCnt; i++) {
        if (fx < leftCursor + 1.0) break
        drawMiniCard(fx, iy, topCardW, topCardH, false, true)
        fx -= topCardW + 1.2
      }
    }
  }

  const tabY = iy + (hasTopBar ? topBarH + Math.max(2.0, ih * 0.08) : 0.0)
  const tabH = Math.max(5.0, iy + ih - tabY)

  let maxDeal = 1
  for (const c of tableauDealCounts) {
    if (c > maxDeal) maxDeal = c
  }
  const hasCounts = tableauDealCounts.length > 0
  const maxLayers = detailed ? 5 : 3

  for (let c = 0; c < numCols; c++) {
    const cx = ix + c * (colW + gapX)
    let dealCnt = 3
    if (hasCounts) {
      const srcIdx = Math.floor((c / Math.max(1, numCols - 1)) * (tableauDealCounts.length - 1))
      dealCnt = tableauDealCounts[Math.min(srcIdx, tableauDealCounts.length - 1)] ?? 1
    }
    const layers = clamp(Math.round((Math.max(1, dealCnt) / maxDeal) * maxLayers), 1, maxLayers)
    const stepY = layers > 1 ? Math.min(miniH * 0.55, (tabH - miniH) / (layers - 1)) : 0.0
    for (let l = 0; l < layers; l++) {
      const isTop = l === layers - 1
      const faceUp = isTop || tableauAllFaceUp
      drawMiniCard(cx, tabY + l * stepY, colW, miniH, faceUp, false, l)
    }
  }

  return finish()
}

const BADGE_SIZE = 13
const BADGE_X = VB_W - BADGE_SIZE - 2
const BADGE_Y = VB_H - BADGE_SIZE - 2
const BADGE_CX = BADGE_X + BADGE_SIZE / 2
const BADGE_CY = BADGE_Y + BADGE_SIZE / 2 + 0.4

function badgeColor(kind: 'g' | 'v' | 'r'): string {
  if (kind === 'v') return 'var(--sol-lay-badge-green, #73eb8c)'
  if (kind === 'r') return 'var(--sol-lay-badge-red, #f07a6b)'
  return 'var(--sol-lay-accent, #f0cc5c)'
}

function escapeXml(str: string): string {
  return str
    .replace(/&/g, '&amp;')
    .replace(/</g, '&lt;')
    .replace(/>/g, '&gt;')
    .replace(/"/g, '&quot;')
}

function renderSpriteSvg(symbols: LayoutIconSymbol[]): string {
  const parts: string[] = [
    '<svg xmlns="http://www.w3.org/2000/svg" width="0" height="0" aria-hidden="true"><defs>'
  ]
  for (const sym of symbols) {
    parts.push(`<symbol id="${sym.id}" viewBox="0 0 ${VB_W} ${VB_H}">`)
    parts.push(
      '<rect x="0.75" y="0.75" width="62.5" height="44.5" rx="5" fill="var(--sol-lay-felt, #0d2117)" stroke="var(--sol-lay-border, rgba(199, 158, 56, 0.45))" stroke-width="1.2"/>'
    )
    if (sym.d) {
      parts.push(`<path d="${sym.d}" fill="var(--sol-lay-down, #8f7752)"/>`)
    }
    if (sym.c) {
      parts.push(
        `<path d="${sym.c}" fill="none" stroke="var(--sol-lay-fc, rgba(199, 158, 56, 0.72))" stroke-width="1" stroke-linejoin="round"/>`
      )
    }
    if (sym.f) {
      parts.push(
        `<path d="${sym.f}" fill="var(--sol-lay-fnd-fill, #3c3422)" stroke="var(--sol-lay-accent, #f0cc5c)" stroke-width="1" stroke-linejoin="round"/>`
      )
    }
    for (const layerPath of sym.u) {
      parts.push(
        `<path d="${layerPath}" fill="var(--sol-lay-up, #f0e8d9)" stroke="var(--sol-lay-up-stroke, rgba(38, 30, 22, 0.62))" stroke-width="0.7" stroke-linejoin="round"/>`
      )
    }
    if (sym.b) {
      const col = badgeColor(sym.b.k)
      parts.push(
        `<g><rect x="${BADGE_X}" y="${BADGE_Y}" width="${BADGE_SIZE}" height="${BADGE_SIZE}" rx="5.2" fill="#100e0c" fill-opacity="0.94" stroke="${col}" stroke-width="1"/><text x="${BADGE_CX}" y="${BADGE_CY}" text-anchor="middle" dominant-baseline="central" fill="${col}" font-size="8.8" font-weight="700" font-family="var(--vp-font-family-mono, monospace)">${escapeXml(sym.b.t)}</text></g>`
      )
    }
    parts.push('</symbol>')
  }
  parts.push('</defs></svg>')
  return parts.join('')
}

export default defineLoader({
  watch: ['../../../../games/manifest.json'],
  load(): LayoutIconsData {
    const here = path.dirname(fileURLToPath(import.meta.url))
    const manifestPath = path.resolve(here, '../../../../games/manifest.json')
    const raw = JSON.parse(fs.readFileSync(manifestPath, 'utf-8')) as { games: ManifestGame[] }

    const symbols: LayoutIconSymbol[] = []
    const sigToId = new Map<string, string>()
    const map: Record<string, string> = {}

    for (const game of raw.games) {
      const geom = buildLayoutGeometry(game)
      const sig = `${geom.u.join(';')}|${geom.d}|${geom.f}|${geom.c}|${geom.b?.t ?? ''}|${geom.b?.k ?? ''}`
      let symId = sigToId.get(sig)
      if (!symId) {
        symId = `sol-lay-${symbols.length}`
        sigToId.set(sig, symId)
        symbols.push({ id: symId, ...geom })
      }
      map[game.id] = symId
    }

    const svgText = renderSpriteSvg(symbols)
    const hash = crypto.createHash('sha256').update(svgText).digest('hex').slice(0, 8)
    const spriteOutPath = path.resolve(here, '../../../public/layout-sprite.svg')
    const existing = fs.existsSync(spriteOutPath) ? fs.readFileSync(spriteOutPath, 'utf-8') : ''
    if (existing !== svgText) {
      fs.mkdirSync(path.dirname(spriteOutPath), { recursive: true })
      fs.writeFileSync(spriteOutPath, svgText, 'utf-8')
    }

    return { hash, map }
  }
})
