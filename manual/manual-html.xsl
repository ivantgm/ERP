<?xml version="1.0" encoding="UTF-8"?>
<!-- Gera o manual.html:  xsltproc -o manual.html manual-html.xsl manual.xml
     Precisa do xsltproc e das folhas de estilo docbook-xsl-ns. -->
<xsl:stylesheet version="1.0" xmlns:xsl="http://www.w3.org/1999/XSL/Transform">
  <xsl:import href="http://cdn.docbook.org/release/xsl/current/html/docbook.xsl"/>
  <xsl:output method="html" encoding="UTF-8" indent="no"/>
  <xsl:param name="chapter.autolabel" select="1"/>
  <xsl:param name="section.autolabel" select="1"/>
  <xsl:param name="section.label.includes.component.label" select="1"/>
  <xsl:param name="toc.section.depth" select="2"/>
  <xsl:param name="generate.toc">book toc,title</xsl:param>
  <xsl:param name="table.borders.with.css" select="0"/>
  <xsl:param name="admon.style"/>
  <xsl:template name="user.head.content">
    <meta name="viewport" content="width=device-width, initial-scale=1"/>
    <style>
      body { font: 16px/1.55 "Segoe UI", Arial, sans-serif; color: #222; max-width: 820px; margin: 0 auto; padding: 24px; }
      h1, h2, h3, h4 { line-height: 1.25; color: #1f3f66; }
      div.chapter, div.appendix { margin-top: 56px; border-top: 2px solid #1f3f66; }
      a { color: #1a5fa8; }
      table { border-collapse: collapse; width: 100%; }
      th, td { border: 1px solid #c4ccd6; padding: 6px 10px; text-align: left; vertical-align: top; }
      th { background: #eaf0f7; }
      p.title { margin: 20px 0 6px; }
      .guibutton, .guilabel, .guimenu, .guisubmenu, .guimenuitem { font-weight: 600; }
      .literal, .filename { font-family: Consolas, monospace; font-size: 0.93em; }
      .keycap, .keycap strong { font-weight: 600; }
      img { max-width: 100%; }
      dt { font-weight: 600; margin-top: 10px; }
      div.toc dt { font-weight: normal; margin-top: 2px; }
      div.tip, div.note, div.important, div.warning { margin: 16px 0; padding: 4px 16px; border: 1px solid #b9cbe0; background: #f3f7fc; }
      div.important { border-color: #e0c98a; background: #fdf8ea; }
      div.warning { border-color: #dda3a3; background: #fdf1f1; }
      div.tip h3, div.note h3, div.important h3, div.warning h3 { font-size: 1em; margin: 8px 0 0; }
      @media print { div.chapter, div.appendix { break-before: page; border: 0; } }
    </style>
  </xsl:template>
</xsl:stylesheet>
