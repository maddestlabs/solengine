---
pageClass: sol-wide-page
aside: false
---

<script setup>
import { useData } from 'vitepress'
const { params } = useData()
</script>

<InventorProfile :slug="params.slug" />
