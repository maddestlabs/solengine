import fs from 'node:fs'
import path from 'node:path'

export default {
  paths() {
    const raw = JSON.parse(
      fs.readFileSync(path.resolve(__dirname, '../inventors.json'), 'utf-8')
    ) as { inventors: { id: string; name: string }[] }
    return raw.inventors.map((inv) => ({
      params: {
        slug: inv.id,
        name: inv.name
      }
    }))
  }
}
