#!/usr/bin/env python3
"""
builds the study guide PDFs from the markdown files

  Study_Guide/HealthWatch_Study_Guide.pdf   every document (README, 01-11, 13, 14) with a table of contents
  Study_Guide/HealthWatch_Quick_Review.pdf  13_QUICK_REVIEW.md only

equations written as $...$ and $$...$$ are converted to MathML before printing, so the PDF
shows real equations and needs no internet. the HTML is printed with a headless Chromium
browser (Brave or Chrome)

usage: python3 Study_Guide/tools/build_pdf.py   (needs: pip install markdown pygments latex2mathml)
set KEEP_HTML=1 to keep the intermediate HTML files in Study_Guide/tools/
"""
import html                       #library to escape text for HTML
import os                         #library for environment settings
import pathlib                    #library for file paths
import re                         #library to find equations and headings
import shutil                     #library to find the browser
import subprocess                 #library to run the browser

import markdown                   #library to turn markdown into HTML
from latex2mathml.converter import convert as latex_to_mathml   #library to turn LaTeX into MathML
from pygments.formatters import HtmlFormatter                    #library for code colours

HERE = pathlib.Path(__file__).resolve().parent
GUIDE = HERE.parent

#documents in the complete PDF, in reading order
COMPLETE = ["README.md", "01_COMPLETE_STUDY_GUIDE.md", "02_HARDWARE_AND_SENSOR_THEORY.md",
            "03_DIGITAL_SIGNAL_PROCESSING.md", "04_MATHEMATICAL_FOUNDATIONS.md", "05_SOURCE_CODE_EXPLANATION.md",
            "06_PROFESSOR_QUESTION_BANK.md", "07_ADVANCED_TECHNICAL_DEFENSE.md", "08_CODE_EXAMINATION.md",
            "09_TROUBLESHOOTING.md", "10_MOCK_EXAMINATIONS.md", "11_FLASHCARDS.md", "13_QUICK_REVIEW.md",
            "14_STUDY_SCHEDULE.md"]

#browsers that can print to PDF without a window
BROWSERS = ["/Applications/Brave Browser.app/Contents/MacOS/Brave Browser",
            "/Applications/Google Chrome.app/Contents/MacOS/Google Chrome",
            "/Applications/Chromium.app/Contents/MacOS/Chromium",
            "chromium", "google-chrome"]

CSS = """
@page { size: A4; margin: 16mm 14mm 16mm 14mm; }
body { font-family: -apple-system, 'Helvetica Neue', Arial, sans-serif; font-size: 10.2pt; line-height: 1.45; color: #1f2328; }
h1 { font-size: 20pt; border-bottom: 2px solid #0969da; padding-bottom: 4px; margin-top: 0; }
h2 { font-size: 14.5pt; margin-top: 18px; border-bottom: 1px solid #d8dee4; padding-bottom: 2px; }
h3 { font-size: 12pt; margin-top: 14px; }
h4 { font-size: 10.8pt; }
p, li { orphans: 3; widows: 3; }
table { border-collapse: collapse; margin: 8px 0; font-size: 8.8pt; width: 100%; page-break-inside: auto; }
tr { page-break-inside: avoid; }
th, td { border: 1px solid #d0d7de; padding: 3px 5px; vertical-align: top; text-align: left; }
th { background: #f6f8fa; }
code { font-family: Menlo, Consolas, monospace; font-size: 8.6pt; background: #f6f8fa; padding: 0 2px; border-radius: 3px; }
pre { background: #f6f8fa; border: 1px solid #d8dee4; border-radius: 4px; padding: 6px 8px; font-size: 8.4pt; line-height: 1.35; white-space: pre-wrap; word-break: break-word; page-break-inside: avoid; }
pre code { background: none; padding: 0; }
img { max-width: 100%; max-height: 235mm; display: block; margin: 8px auto; page-break-inside: avoid; }
math[display="block"] { display: block; margin: 8px 0; font-size: 11pt; }
math { font-size: 10.8pt; }
blockquote { border-left: 3px solid #0969da; margin: 6px 0; padding: 2px 10px; color: #424a53; background: #f6f8fa; }
.doc { page-break-before: always; }
.cover { text-align: center; padding-top: 70mm; }
.cover h1 { border: none; font-size: 28pt; }
.toc ol { list-style: none; padding-left: 0; }
.toc li { margin: 2px 0; }
.toc .l2 { padding-left: 18px; font-size: 9pt; color: #424a53; }
.toc a { color: #1f2328; text-decoration: none; }
hr { border: none; border-top: 1px solid #d8dee4; margin: 12px 0; }
"""


def protect_code(text):
  #take code blocks and inline code out of the text so their $ signs are not read as equations
  stored = []

  def keep(match):
    stored.append(match.group(0))
    return f"\x00CODE{len(stored) - 1}\x00"

  text = re.sub(r"(?ms)^```.*?^```", keep, text)
  text = re.sub(r"`[^`\n]+`", keep, text)
  return text, stored


def restore_code(text, stored):
  return re.sub(r"\x00CODE(\d+)\x00", lambda match: stored[int(match.group(1))], text)


def convert_math(text, problems):
  #turn $$...$$ and $...$ into MathML placeholders, filled in after the markdown step
  equations = []

  def to_mathml(latex, display):
    try:
      mathml = latex_to_mathml(latex, display="block" if display else "inline")
    except Exception as error:
      problems.append(f"{latex[:60]}: {error}")
      mathml = f"<code>{html.escape(latex)}</code>"
    equations.append(mathml)
    return f"\x00MATH{len(equations) - 1}\x00"

  text = re.sub(r"(?s)\$\$(.+?)\$\$", lambda match: "\n\n" + to_mathml(match.group(1).strip(), True) + "\n\n", text)
  text = re.sub(r"(?<![\\$\w])\$(?!\s)([^$\n]+?)(?<!\s)\$(?!\w)", lambda match: to_mathml(match.group(1), False), text)
  return text, equations


def render(markdown_text, prefix, problems):
  #markdown text to HTML, with equations, highlighted code and heading ids unique to this document
  text, code = protect_code(markdown_text)

  #python-markdown needs a blank line before a list that follows a paragraph line (GitHub does not)
  text = re.sub(r"(?m)^((?![ \t]*([-*]|\d+\.)[ \t])(?![ \t]*\|)[^\n]*\S[^\n]*)\n([ \t]*(?:[-*]|\d+\.)[ \t])", r"\1\n\n\3", text)
  text, equations = convert_math(text, problems)
  text = restore_code(text, code)
  converter = markdown.Markdown(extensions=["tables", "fenced_code", "codehilite", "toc", "sane_lists", "attr_list"],
                                extension_configs={"codehilite": {"guess_lang": False, "css_class": "codehilite"},
                                                   "toc": {"permalink": False}})
  body = converter.convert(text)
  body = re.sub(r"\x00MATH(\d+)\x00", lambda match: equations[int(match.group(1))], body)

  #escaped pipes that survived inside table code cells
  body = body.replace("\\|", "|")

  #make heading ids and same-document links unique in the combined file
  body = re.sub(r'id="([^"]+)"', lambda match: f'id="{prefix}-{match.group(1)}"', body)
  body = re.sub(r'href="#([^"]+)"', lambda match: f'href="#{prefix}-{match.group(1)}"', body)
  return body, converter.toc_tokens


def toc_html(entries):
  #two-level table of contents for the combined PDF
  lines = ['<div class="toc"><h1>Contents</h1><ol>']
  for prefix, tokens in entries:
    for token in tokens:
      lines.append(f'<li><a href="#{prefix}-{token["id"]}"><b>{token["name"]}</b></a></li>')
      for child in token["children"]:
        lines.append(f'<li class="l2"><a href="#{prefix}-{child["id"]}">{child["name"]}</a></li>')
  lines.append("</ol></div>")
  return "\n".join(lines)


def page(title, body):
  style = CSS + HtmlFormatter(style="friendly").get_style_defs(".codehilite")
  return f"<!doctype html><html><head><meta charset='utf-8'><title>{html.escape(title)}</title><style>{style}</style></head><body>{body}</body></html>"


def find_browser():
  for candidate in BROWSERS:
    if os.path.exists(candidate) or shutil.which(candidate):
      return candidate
  return None


def print_pdf(browser, html_path, pdf_path):
  #headless print; the virtual time budget gives the SVG images time to load
  subprocess.run([browser, "--headless=new", "--disable-gpu", "--no-pdf-header-footer",
                  "--virtual-time-budget=20000", f"--print-to-pdf={pdf_path}", html_path.as_uri()],
                 check=True, capture_output=True)


def main():
  problems = []

  #complete guide: cover, contents, then every document on a new page
  sections, entries = [], []
  for number, name in enumerate(COMPLETE):
    prefix = f"d{number:02d}"
    body, tokens = render((GUIDE / name).read_text(), prefix, problems)
    sections.append(f'<div class="doc">{body}</div>')
    entries.append((prefix, tokens))
  cover = ('<div class="cover"><h1>HealthWatch</h1><h2>Complete Technical Study Guide</h2>'
           '<p>ESP32 · MPU6050 · MAX30102 · BLE · iPhone app</p>'
           '<p>Firmware, signal processing, mathematics, source code, question bank, defense, mock exams</p></div>')
  complete_html = GUIDE / "tools" / "study_guide.html"
  complete_html.write_text(page("HealthWatch Study Guide", cover + '<div class="doc">' + toc_html(entries) + "</div>" + "".join(sections)))

  #quick review on its own
  body, _ = render((GUIDE / "13_QUICK_REVIEW.md").read_text(), "q", problems)
  quick_html = GUIDE / "tools" / "quick_review.html"
  quick_html.write_text(page("HealthWatch Quick Review", body))

  #the HTML lives in tools/, so point image paths one level up
  for path in (complete_html, quick_html):
    path.write_text(path.read_text().replace('src="images/', 'src="../images/'))

  for problem in problems:
    print("equation not converted:", problem)

  browser = find_browser()
  if browser is None:
    print("no Chromium-based browser found: HTML written to", complete_html, "and", quick_html)
    return
  print_pdf(browser, complete_html, GUIDE / "HealthWatch_Study_Guide.pdf")
  print_pdf(browser, quick_html, GUIDE / "HealthWatch_Quick_Review.pdf")
  print("wrote HealthWatch_Study_Guide.pdf and HealthWatch_Quick_Review.pdf")

  #the HTML is only an intermediate step; KEEP_HTML=1 keeps it for viewing in a browser
  if not os.environ.get("KEEP_HTML"):
    complete_html.unlink()
    quick_html.unlink()


if __name__ == "__main__":
  main()
