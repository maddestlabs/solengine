import { defineConfig } from 'vitepress'
import { withMermaid } from 'vitepress-plugin-mermaid'
import path from 'node:path'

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
        rewriteRepoRelativeLinks(md)
      }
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
        { text: "Player's Guide", link: '/guide/' },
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
            { text: 'Eatscript Language & Stdlib', link: '/engine/eatscript' }
          ]
        },
        {
          text: 'Play Online',
          link: 'https://solitaireengine.org/',
          target: '_blank',
          rel: 'noreferrer'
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
              { text: 'Browse All 53 Games →', link: '/games/' },
              { text: 'Create & Eatscript API →', link: '/engine/' }
            ]
          }
        ],

        '/games/': [
          {
            text: 'Game Encyclopedia',
            items: [
              { text: 'Interactive Game Library', link: '/games/' },
              { text: 'Taxonomy & Coverage Tree', link: '/games/README' },
              { text: 'Master Bibliography', link: '/games/REFERENCES' }
            ]
          },
          {
            text: 'Klondike Family',
            collapsed: false,
            items: [
              { text: 'Family Overview', link: '/games/klondike/README' },
              { text: 'Klondike (Draw 1 & 3)', link: '/games/klondike/klondike' },
              { text: 'Easthaven', link: '/games/klondike/easthaven' }
            ]
          },
          {
            text: 'FreeCell Family',
            collapsed: false,
            items: [
              { text: 'Family Overview', link: '/games/freecell/README' },
              { text: 'FreeCell', link: '/games/freecell/freecell' },
              { text: "Baker's Game", link: '/games/freecell/bakers-game' },
              { text: 'Eight Off', link: '/games/freecell/eight-off' },
              { text: 'Seahaven Towers', link: '/games/freecell/seahaven-towers' },
              { text: 'Penguin', link: '/games/freecell/penguin' }
            ]
          },
          {
            text: 'Spider Family',
            collapsed: false,
            items: [
              { text: 'Family Overview', link: '/games/spider/README' },
              { text: 'Spider (1, 2 & 4 Suits)', link: '/games/spider/spider' },
              { text: 'Spiderette', link: '/games/spider/spiderette' }
            ]
          },
          {
            text: 'Canfield Family',
            collapsed: false,
            items: [
              { text: 'Family Overview', link: '/games/canfield/README' },
              { text: 'Canfield', link: '/games/canfield/canfield' },
              { text: 'Rainbow', link: '/games/canfield/rainbow' }
            ]
          },
          {
            text: 'Forty Thieves Family',
            collapsed: false,
            items: [
              { text: 'Family Overview', link: '/games/forty-thieves/README' },
              { text: 'Forty Thieves', link: '/games/forty-thieves/forty-thieves' }
            ]
          },
          {
            text: 'Fan & Classic Builders',
            collapsed: false,
            items: [
              { text: 'Fan Family Overview', link: '/games/fan/README' },
              { text: 'La Belle Lucie', link: '/games/fan/la-belle-lucie' },
              { text: 'The Fan', link: '/games/fan/the-fan' },
              { text: 'Cruel', link: '/games/fan/cruel' },
              { text: "Baker's Dozen", link: '/games/bakers-dozen/bakers-dozen' },
              { text: 'Calculation', link: '/games/calculation/calculation' },
              { text: 'Flower Garden', link: '/games/flower-garden/flower-garden' },
              { text: 'Auld Lang Syne', link: '/games/auld-lang-syne/auld-lang-syne' }
            ]
          },
          {
            text: 'Scorpion Family',
            collapsed: false,
            items: [
              { text: 'Family Overview', link: '/games/scorpion/README' },
              { text: 'Scorpion', link: '/games/scorpion/scorpion' },
              { text: 'Wasp', link: '/games/scorpion/wasp' }
            ]
          },
          {
            text: 'Pyramid Family',
            collapsed: false,
            items: [
              { text: 'Family Overview', link: '/games/pyramid/README' },
              { text: 'Pyramid', link: '/games/pyramid/pyramid' },
              { text: 'Giza', link: '/games/pyramid/giza' }
            ]
          },
          {
            text: 'Golf Family',
            collapsed: false,
            items: [
              { text: 'Family Overview', link: '/games/golf/README' },
              { text: 'Golf', link: '/games/golf/golf' },
              { text: 'TriPeaks', link: '/games/golf/tri-peaks' },
              { text: 'Black Hole', link: '/games/golf/black-hole' },
              { text: 'Clockwork Dial', link: '/games/golf/clockwork-dial' }
            ]
          },
          {
            text: 'Pairing & Addition',
            collapsed: true,
            items: [
              { text: 'Simple Addition Overview', link: '/games/simple-addition/README' },
              { text: 'Block Ten', link: '/games/simple-addition/block-ten' },
              { text: 'Elevens', link: '/games/simple-addition/elevens' },
              { text: 'Thirteens', link: '/games/simple-addition/thirteens' },
              { text: 'Fourteens', link: '/games/simple-addition/fourteens' },
              { text: 'Simple Pairs Overview', link: '/games/simple-pairs/README' },
              { text: 'Simple Pairs', link: '/games/simple-pairs/simple-pairs' },
              { text: 'Monte Carlo', link: '/games/simple-pairs/monte-carlo' },
              { text: 'Nestor', link: '/games/simple-pairs/nestor' },
              { text: 'Doublets', link: '/games/simple-pairs/doublets' },
              { text: 'Aces Up', link: '/games/aces-up/aces-up' }
            ]
          },
          {
            text: 'Compression & Grid',
            collapsed: true,
            items: [
              { text: 'Accordion Overview', link: '/games/accordion/README' },
              { text: 'Accordion', link: '/games/accordion/accordion' },
              { text: 'Accordion (32-Card)', link: '/games/accordion/accordion-32' },
              { text: 'Betrothal', link: '/games/accordion/betrothal' },
              { text: 'Gaps (Montana)', link: '/games/gaps/gaps' }
            ]
          },
          {
            text: 'Memory & Modern',
            collapsed: true,
            items: [
              { text: 'Memory Overview', link: '/games/memory/README' },
              { text: 'Memory (Concentration)', link: '/games/memory/memory' },
              { text: 'Scoundrel Overview', link: '/games/scoundrel/README' },
              { text: 'Scoundrel', link: '/games/scoundrel/scoundrel' },
              { text: 'Scoundrel in Training', link: '/games/scoundrel/scoundrel-in-training' },
              { text: 'Poker Squares', link: '/games/poker-squares/poker-squares' }
            ]
          },
          {
            text: 'Yukon Family',
            collapsed: false,
            items: [
              { text: 'Family Overview', link: '/games/yukon/README' },
              { text: 'Yukon', link: '/games/yukon/yukon' },
              { text: 'Russian Solitaire', link: '/games/yukon/russian-solitaire' }
            ]
          }
        ],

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
              { text: 'Browse All 53 Games →', link: '/games/' }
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
