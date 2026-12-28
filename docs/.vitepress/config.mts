import { defineConfig, type DefaultTheme } from 'vitepress'
import { withMermaid } from 'vitepress-plugin-mermaid'
import fs from 'node:fs'
import path from 'node:path'

interface CatalogEntry {
  id: string
  name: string
  family: string
  solengine?: {
    status?: string
    doc?: string | null
  }
}

const ACTIVE_STATUSES = new Set(['documented', 'implemented', 'solver-tuned'])

const GAMES_DIR = path.resolve(__dirname, '../games')
const CATALOG_GAMES: CatalogEntry[] = (
  JSON.parse(fs.readFileSync(path.join(GAMES_DIR, 'catalog.json'), 'utf-8')) as {
    games: CatalogEntry[]
  }
).games

const ACTIVE_GAME_COUNT = CATALOG_GAMES.filter(
  (g) => ACTIVE_STATUSES.has(g.solengine?.status ?? '') && Boolean(g.solengine?.doc)
).length
const GAMES_PLUS = `${Math.floor(ACTIVE_GAME_COUNT / 100) * 100}+`

function replaceDocTokensInString(text: string): string {
  return text
    .replaceAll('{{GAMES_PLUS}}', GAMES_PLUS)
    .replaceAll('{{GAMES_COUNT}}', String(ACTIVE_GAME_COUNT))
}

function replaceDocTokens<T>(value: T): T {
  if (typeof value === 'string') {
    return replaceDocTokensInString(value) as T
  }
  if (Array.isArray(value)) {
    return value.map((item) => replaceDocTokens(item)) as T
  }
  if (value && typeof value === 'object') {
    const out: Record<string, unknown> = {}
    for (const [k, v] of Object.entries(value as Record<string, unknown>)) {
      out[k] = replaceDocTokens(v)
    }
    return out as T
  }
  return value
}

function replaceDocTokensInMarkdown(md: any) {
  md.core.ruler.before('normalize', 'solengine_doc_tokens', (state: any) => {
    if (typeof state.src === 'string' && state.src.includes('{{GAMES_')) {
      state.src = replaceDocTokensInString(state.src)
    }
  })
}

/**
 * Dynamically builds per-family `/games/<dir>/` sidebars plus a compact `/games/`
 * index sidebar directly from `docs/games/catalog.json`.
 *
 * Splitting by directory keeps each game page's sidebar to only its own family
 * (~5–50 links) instead of hydrating all 690+ game links on every page.
 */
function buildGamesSidebars(): Record<string, DefaultTheme.SidebarItem[]> {
  const gamesDir = GAMES_DIR
  const collator = new Intl.Collator(undefined, { numeric: true, sensitivity: 'base' })

  const byFamily = new Map<string, { dir: string; games: CatalogEntry[] }>()
  for (const g of CATALOG_GAMES) {
    const status = g.solengine?.status ?? ''
    const doc = g.solengine?.doc
    if (!ACTIVE_STATUSES.has(status) || !doc) continue
    const family = g.family || 'Other'
    const dir = doc.includes('/') ? doc.split('/')[0] : ''
    let bucket = byFamily.get(family)
    if (!bucket) {
      bucket = { dir, games: [] }
      byFamily.set(family, bucket)
    }
    bucket.games.push(g)
  }

  const encyclopediaNav: DefaultTheme.SidebarItem = {
    text: 'Game Encyclopedia',
    items: [
      { text: 'Interactive Game Library', link: '/games/' },
      { text: 'Inventors & Creators', link: '/games/inventors/' },
      { text: 'Taxonomy & Coverage Tree', link: '/games/README' },
      { text: 'Master Bibliography', link: '/games/REFERENCES' }
    ]
  }

  const sortedFamilies = Array.from(byFamily.keys()).sort((a, b) => collator.compare(a, b))
  const familyOverviewItems: DefaultTheme.SidebarItem[] = []
  const byDirGroups = new Map<string, DefaultTheme.SidebarItem[]>()

  for (const family of sortedFamilies) {
    const { dir, games } = byFamily.get(family)!
    games.sort((a, b) => collator.compare(a.name, b.name))

    const items: DefaultTheme.SidebarItem[] = []
    const hasReadme = Boolean(dir && fs.existsSync(path.join(gamesDir, dir, 'README.md')))
    if (hasReadme) {
      items.push({ text: 'Family Overview', link: `/games/${dir}/README` })
    }

    // Deduplicate variants that share a single markdown spec (e.g. Klondike Draw 1 & 3)
    const byLink = new Map<string, string[]>()
    for (const g of games) {
      const doc = g.solengine!.doc!
      const link = `/games/${doc.replace(/\.md$/i, '')}`
      const names = byLink.get(link) ?? []
      names.push(g.name)
      byLink.set(link, names)
    }

    let firstGameLink: string | null = null
    for (const [link, names] of byLink.entries()) {
      if (!firstGameLink) firstGameLink = link
      let text = names[0]
      if (names.length > 1) {
        const base = names[0].replace(/\s*\([^)]*\)\s*$/, '').trim()
        text = base || names[0]
      }
      items.push({ text, link })
    }

    const landingLink = hasReadme ? `/games/${dir}/README` : firstGameLink
    if (landingLink) {
      familyOverviewItems.push({
        text: `${family} (${byLink.size})`,
        link: landingLink
      })
    }

    if (dir) {
      const groups = byDirGroups.get(dir) ?? []
      groups.push({
        text: `${family} (${byLink.size})`,
        collapsed: false,
        items
      })
      byDirGroups.set(dir, groups)
    }
  }

  const sidebars: Record<string, DefaultTheme.SidebarItem[]> = {
    '/games/': [
      encyclopediaNav,
      {
        text: `Game Families (${familyOverviewItems.length})`,
        collapsed: false,
        items: familyOverviewItems
      }
    ]
  }

  for (const [dir, groups] of byDirGroups.entries()) {
    sidebars[`/games/${dir}/`] = [
      encyclopediaNav,
      ...groups
    ]
  }

  return sidebars
}

const REPO_BLOB_BASE = 'https://github.com/maddestlabs/solengine/blob/main/'

/**
 * Rewrites relative links that escape the `docs/` root (e.g. `../../../games/freecell.eats#L171-L211`)
 * into live GitHub blob URLs so the same Markdown works both on GitHub and on solitaireengine.org/docs.
 */
function rewriteRepoRelativeLinks(md: any) {
  const defaultRender =
    md.renderer.rules.link_open ||
    ((tokens: any, idx: number, options: any, _env: any, self: any) =>
      self.renderToken(tokens, idx, options))

  md.renderer.rules.link_open = (tokens: any, idx: number, options: any, env: any, self: any) => {
    const token = tokens[idx]
    const hrefIndex = token.attrIndex('href')
    if (hrefIndex >= 0) {
      const href: string = token.attrs[hrefIndex][1]
      if (
        href &&
        !href.startsWith('http://') &&
        !href.startsWith('https://') &&
        !href.startsWith('#') &&
        !href.startsWith('/') &&
        !href.startsWith('mailto:')
      ) {
        const relPath: string = env?.relativePath || ''
        const [rawPath, hash] = href.split('#')
        const resolvedFromDocs = path.posix.normalize(path.posix.join(path.posix.dirname(relPath), rawPath))
        if (resolvedFromDocs.startsWith('../')) {
          const repoRel = resolvedFromDocs.replace(/^(\.\.\/)+/, '')
          const ghUrl = REPO_BLOB_BASE + repoRel + (hash ? `#${hash}` : '')
          token.attrs[hrefIndex][1] = ghUrl
          token.attrSet('target', '_blank')
          token.attrSet('rel', 'noreferrer')
        } else if (
          rawPath.endsWith('_TEMPLATE.md') ||
          rawPath.endsWith('catalog.json') ||
          resolvedFromDocs.startsWith('pipelines/') ||
          resolvedFromDocs.startsWith('design/')
        ) {
          const ghUrl = REPO_BLOB_BASE + 'docs/' + resolvedFromDocs + (hash ? `#${hash}` : '')
          token.attrs[hrefIndex][1] = ghUrl
          token.attrSet('target', '_blank')
          token.attrSet('rel', 'noreferrer')
        }
      }
    }
    return defaultRender(tokens, idx, options, env, self)
  }
}

export default withMermaid(
  defineConfig({
    title: 'SolEngine',
    titleTemplate: ':title | SolEngine Docs',
    description:
      'SolEngine — Procedural Solitaire Sandbox. Encyclopedia of solitaire rules, histories, and math alongside the Eatscript & Engine API reference.',
    base: '/docs/',
    appearance: 'dark',
    cleanUrls: true,
    lastUpdated: true,
    srcExclude: ['**/_TEMPLATE.md', 'pipelines/**', 'design/**'],

    head: [
      ['link', { rel: 'icon', type: 'image/svg+xml', href: '/docs/solengine_logo.svg' }],
      ['link', { rel: 'icon', type: 'image/x-icon', href: '/docs/favicon.ico' }],
      ['meta', { name: 'theme-color', content: '#14110e' }],
      ['link', { rel: 'preconnect', href: 'https://fonts.googleapis.com' }],
      ['link', { rel: 'preconnect', href: 'https://fonts.gstatic.com', crossorigin: '' }],
      [
        'link',
        {
          rel: 'stylesheet',
          href: 'https://fonts.googleapis.com/css2?family=Cinzel:wght@600;700&family=Montserrat:wght@400;500;600;700&family=Roboto+Mono:wght@400;500;600&display=swap'
        }
      ]
    ],

    markdown: {
      math: true,
      config: (md) => {
        replaceDocTokensInMarkdown(md)
        rewriteRepoRelativeLinks(md)
      }
    },

    transformPageData(pageData) {
      if (pageData.title) pageData.title = replaceDocTokensInString(pageData.title)
      if (pageData.description) pageData.description = replaceDocTokensInString(pageData.description)
      if (pageData.frontmatter) pageData.frontmatter = replaceDocTokens(pageData.frontmatter)
    },

    mermaid: {
      theme: 'dark',
      themeVariables: {
        primaryColor: '#26241f',
        primaryTextColor: '#e8e0cc',
        primaryBorderColor: '#c79e38',
        lineColor: '#c79e38',
        secondaryColor: '#1c1814',
        tertiaryColor: '#332e29'
      }
    },

    // Ignore repo-relative source links that VitePress's static link checker inspects pre-render
    ignoreDeadLinks: [
      /\.eats(#.*)?$/,
      /^\.\.\/\.\.\//,
      /^\.\.\/(pipelines|design)\//,
      /catalog\.json$/,
      /_TEMPLATE(\.md)?$/
    ],

    themeConfig: {
      logo: '/solengine_logo.svg',
      siteTitle: 'SolEngine Docs',

      search: {
        provider: 'local',
        options: {
          detailedView: true
        }
      },

      nav: [
        { text: 'Game Library', link: '/games/' },
        {
          text: 'Create & API',
          items: [
            { text: '⚡ One-Page API Cheatsheet', link: '/engine/cheatsheet' },
            { text: 'Engine & Eatscript Overview', link: '/engine/' },
            { text: 'Packages, Presets & Gists', link: '/engine/packages' },
            { text: 'Games, Rules & Layouts', link: '/engine/games' },
            { text: 'Decks & Card Backs', link: '/engine/decks' },
            { text: 'Themes, ProcTex & PostFX', link: '/engine/themes' },
            { text: 'Audio, Ambience & Music', link: '/engine/audio' },
            { text: 'Victory Animations', link: '/engine/victory' },
            { text: 'Eatscript Language & Stdlib', link: '/engine/eatscript' }
          ]
        },
        {
          text: 'Play Online',
          items: [
            {
              items: [
                { text: 'Full SolEngine', link: 'https://solitaireengine.org/', target: '_blank', rel: 'noreferrer' },
                { text: 'SolLite (400 KB)', link: '/sollite/index.html', target: '_blank', rel: 'noreferrer' }
              ]
            },
            {
              items: [
                { text: "Player's Guide", link: '/guide/' }
              ]
            }
          ]
        }
      ],

      sidebar: {
        '/guide/': [
          {
            text: "Player's Guide",
            items: [
              { text: 'Getting Started', link: '/guide/' },
              { text: 'Controls & Gestures', link: '/guide/controls' },
              { text: 'Desktop, Web & Mobile', link: '/guide/platforms' },
              { text: 'Features & Customization', link: '/guide/features' }
            ]
          },
          {
            text: 'Explore Further',
            items: [
              { text: `Browse ${GAMES_PLUS} Games →`, link: '/games/' },
              { text: 'Create & Eatscript API →', link: '/engine/' }
            ]
          }
        ],

        ...buildGamesSidebars(),

        '/engine/': [
          {
            text: 'API Reference',
            items: [
              { text: '⚡ One-Page API Cheatsheet', link: '/engine/cheatsheet' },
              { text: 'Engine & Eatscript Overview', link: '/engine/' }
            ]
          },
          {
            text: 'Subsystem Guides',
            items: [
              { text: 'Packages, Presets & Gists', link: '/engine/packages' },
              { text: 'Games, Rules & Layouts', link: '/engine/games' },
              { text: 'Decks & Card Backs', link: '/engine/decks' },
              { text: 'Themes, ProcTex & PostFX', link: '/engine/themes' },
              { text: 'Audio, Ambience & Music', link: '/engine/audio' },
              { text: 'Victory Animations', link: '/engine/victory' },
              { text: 'Eatscript Language & Stdlib', link: '/engine/eatscript' }
            ]
          },
          {
            text: 'Specifications',
            items: [
              { text: 'Eatscript v2 Unified Format', link: '/eats-v2-revamp' }
            ]
          },
          {
            text: 'Game Encyclopedia',
            items: [
              { text: `Browse ${GAMES_PLUS} Games →`, link: '/games/' }
            ]
          }
        ],

        '/': [
          {
            text: 'Start Here',
            items: [
              { text: 'Home', link: '/' },
              { text: 'Interactive Game Library', link: '/games/' },
              { text: 'Engine & Eatscript', link: '/engine/' },
              { text: 'Eatscript v2 Specification', link: '/eats-v2-revamp' }
            ]
          }
        ]
      },

      socialLinks: [
        { icon: 'github', link: 'https://github.com/maddestlabs/solengine' }
      ],

      editLink: {
        pattern: 'https://github.com/maddestlabs/solengine/edit/main/docs/:path',
        text: 'Edit this page on GitHub'
      },

      footer: {
        message: 'Released under the GPL-3.0 License · Procedural Solitaire Sandbox',
        copyright: 'SolEngine · <a href="https://solitaireengine.org/" target="_blank" rel="noreferrer">solitaireengine.org</a>'
      }
    }
  })
)
