import { ref } from 'vue'

/**
 * Lightweight shared state linking prose `<ZoneRef>` elements with `<GameLayoutDiagram>`.
 * Holds the set of currently highlighted zone indices (e.g. `4` or `2,3,5,6`).
 */
export const highlightedZoneIndices = ref<number[]>([])

export function parseZoneSpec(spec: string | number | undefined): number[] {
  if (spec === undefined || spec === null) return []
  const out: number[] = []
  for (const part of String(spec).split(',')) {
    const trimmed = part.trim()
    if (!trimmed) continue
    const range = trimmed.match(/^(\d+)\s*(?:-|\.\.|–)\s*(\d+)$/)
    if (range) {
      const a = Number(range[1])
      const b = Number(range[2])
      for (let i = Math.min(a, b); i <= Math.max(a, b); i++) out.push(i)
    } else if (/^\d+$/.test(trimmed)) {
      out.push(Number(trimmed))
    }
  }
  return out
}
