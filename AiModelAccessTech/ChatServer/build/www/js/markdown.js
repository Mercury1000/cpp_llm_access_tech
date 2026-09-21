/**
 * markdown.js - 轻量级 Markdown 解析渲染
 * 功能:解析 markdown 文本为 HTML,代码块语法高亮 + 一键复制
 * 说明:不依赖外部库,适配流式增量渲染(每次用完整累积文本重新解析)
 */
(function (global) {
  'use strict';

  // HTML 转义,防止注入
  function escapeHtml(str) {
    return String(str)
      .replace(/&/g, '&amp;')
      .replace(/</g, '&lt;')
      .replace(/>/g, '&gt;')
      .replace(/"/g, '&quot;')
      .replace(/'/g, '&#39;');
  }

  // 简易语法高亮:关键字/字符串/注释/数字/函数调用
  var KEYWORDS = [
    'function', 'return', 'if', 'else', 'for', 'while', 'do', 'switch', 'case',
    'break', 'continue', 'var', 'let', 'const', 'new', 'class', 'extends',
    'import', 'export', 'from', 'default', 'try', 'catch', 'finally', 'throw',
    'async', 'await', 'typeof', 'instanceof', 'in', 'of', 'null', 'undefined',
    'true', 'false', 'this', 'void', 'delete', 'yield', 'static', 'get', 'set',
    'int', 'float', 'double', 'char', 'bool', 'boolean', 'string', 'long',
    'short', 'unsigned', 'signed', 'struct', 'enum', 'union', 'typedef',
    'public', 'private', 'protected', 'virtual', 'override', 'template',
    'typename', 'namespace', 'using', 'include', 'define', 'ifdef', 'ifndef',
    'endif', 'auto', 'register', 'volatile', 'extern', 'inline', 'sizeof',
    'def', 'lambda', 'pass', 'raise', 'with', 'as', 'is', 'not', 'and', 'or',
    'None', 'True', 'False', 'print', 'self', 'go', 'func', 'package', 'chan',
    'defer', 'range', 'map', 'interface', 'impl', 'fn', 'mut', 'pub', 'match',
    'select', 'insert', 'update', 'delete', 'where', 'join', 'group', 'order',
    'by', 'limit', 'values', 'create', 'table', 'primary', 'key', 'foreign'
  ];

  function highlightCode(code, lang) {
    var escaped = escapeHtml(code);
    // 注释(单行 // # 与多行 /* */)
    escaped = escaped.replace(/(\/\*[\s\S]*?\*\/|\/\/[^\n]*|#[^\n]*)/g, function (m) {
      return '<span class="tok-com">' + m + '</span>';
    });
    // 字符串
    escaped = escaped.replace(/(&quot;(?:[^&]|&(?!quot;))*?&quot;|&#39;(?:[^&]|&(?!#39;))*?&#39;|`[^`]*`)/g, function (m) {
      return '<span class="tok-str">' + m + '</span>';
    });
    // 数字
    escaped = escaped.replace(/\b(\d+\.?\d*)\b/g, '<span class="tok-num">$1</span>');
    // 关键字
    var kwPattern = new RegExp('\\b(' + KEYWORDS.join('|') + ')\\b', 'g');
    escaped = escaped.replace(kwPattern, function (m) {
      return '<span class="tok-kw">' + m + '</span>';
    });
    // 函数调用
    escaped = escaped.replace(/\b([a-zA-Z_][a-zA-Z0-9_]*)(?=\s*\()/g, function (m) {
      if (KEYWORDS.indexOf(m) !== -1) return m;
      return '<span class="tok-fn">' + m + '</span>';
    });
    return escaped;
  }

  // 渲染代码块(带语言标签与复制按钮)
  function renderCodeBlock(code, lang) {
    var langLabel = lang ? escapeHtml(lang) : 'code';
    var highlighted = highlightCode(code, lang);
    return (
      '<div class="code-block">' +
      '<div class="code-block-header">' +
      '<span>' + langLabel + '</span>' +
      '<button class="code-copy-btn" type="button">复制</button>' +
      '</div>' +
      '<pre><code data-raw="' + escapeHtml(code).replace(/\n/g, '&#10;') + '">' +
      highlighted +
      '</code></pre>' +
      '</div>'
    );
  }

  // 行内样式:粗体/斜体/行内代码/链接/删除线
  function renderInline(text) {
    var s = escapeHtml(text);
    // 行内代码(先处理,避免内部被其他规则影响)
    s = s.replace(/`([^`]+)`/g, '<code class="inline-code">$1</code>');
    // 图片转链接处理(不支持图片展示,显示为链接)
    s = s.replace(/!\[([^\]]*)\]\(([^)]+)\)/g, '<a href="$2" target="_blank" rel="noopener">$1</a>');
    // 链接
    s = s.replace(/\[([^\]]+)\]\(([^)]+)\)/g, '<a href="$2" target="_blank" rel="noopener">$1</a>');
    // 粗体
    s = s.replace(/\*\*([^*]+)\*\*/g, '<strong>$1</strong>');
    s = s.replace(/__([^_]+)__/g, '<strong>$1</strong>');
    // 斜体
    s = s.replace(/(^|[^*])\*([^*\n]+)\*/g, '$1<em>$2</em>');
    // 删除线
    s = s.replace(/~~([^~]+)~~/g, '<del>$1</del>');
    return s;
  }

  /**
   * 将 markdown 文本解析为 HTML
   * @param {string} md markdown 原文
   * @returns {string} HTML 字符串
   */
  function render(md) {
    if (!md) return '';
    var text = String(md).replace(/\r\n/g, '\n');

    // 1. 先提取围栏代码块,用占位符替换,防止内部内容被段落规则处理
    var codeBlocks = [];
    text = text.replace(/```([^\n`]*)\n([\s\S]*?)```/g, function (m, lang, code) {
      var idx = codeBlocks.length;
      codeBlocks.push(renderCodeBlock(code.replace(/\n$/, ''), lang.trim()));
      return '\u0000CODEBLOCK' + idx + '\u0000';
    });
    // 未闭合的代码块(流式输出中途)也按代码块处理
    text = text.replace(/```([^\n`]*)\n([\s\S]*)$/g, function (m, lang, code) {
      var idx = codeBlocks.length;
      codeBlocks.push(renderCodeBlock(code.replace(/\n$/, ''), lang.trim()));
      return '\u0000CODEBLOCK' + idx + '\u0000';
    });

    var lines = text.split('\n');
    var html = [];
    var i = 0;

    while (i < lines.length) {
      var line = lines[i];

      // 代码块占位符
      var cbMatch = line.match(/^\u0000CODEBLOCK(\d+)\u0000$/);
      if (cbMatch) {
        html.push(codeBlocks[parseInt(cbMatch[1], 10)]);
        i++;
        continue;
      }

      // 空行
      if (line.trim() === '') {
        i++;
        continue;
      }

      // 标题
      var hMatch = line.match(/^(#{1,6})\s+(.*)$/);
      if (hMatch) {
        var level = hMatch[1].length;
        html.push('<h' + level + '>' + renderInline(hMatch[2]) + '</h' + level + '>');
        i++;
        continue;
      }

      // 水平线
      if (/^(\*{3,}|-{3,}|_{3,})\s*$/.test(line)) {
        html.push('<hr>');
        i++;
        continue;
      }

      // 引用块
      if (/^>\s?/.test(line)) {
        var quoteLines = [];
        while (i < lines.length && /^>\s?/.test(lines[i])) {
          quoteLines.push(lines[i].replace(/^>\s?/, ''));
          i++;
        }
        html.push('<blockquote>' + renderInline(quoteLines.join('<br>')) + '</blockquote>');
        continue;
      }

      // 无序列表
      if (/^\s*[-*+]\s+/.test(line)) {
        var items = [];
        while (i < lines.length && /^\s*[-*+]\s+/.test(lines[i])) {
          items.push('<li>' + renderInline(lines[i].replace(/^\s*[-*+]\s+/, '')) + '</li>');
          i++;
        }
        html.push('<ul>' + items.join('') + '</ul>');
        continue;
      }

      // 有序列表
      if (/^\s*\d+\.\s+/.test(line)) {
        var oItems = [];
        while (i < lines.length && /^\s*\d+\.\s+/.test(lines[i])) {
          oItems.push('<li>' + renderInline(lines[i].replace(/^\s*\d+\.\s+/, '')) + '</li>');
          i++;
        }
        html.push('<ol>' + oItems.join('') + '</ol>');
        continue;
      }

      // 表格
      if (line.indexOf('|') !== -1 && i + 1 < lines.length &&
          /^\s*\|?[\s:|-]+\|?\s*$/.test(lines[i + 1]) && lines[i + 1].indexOf('-') !== -1) {
        var headerCells = line.split('|').map(function (c) { return c.trim(); })
          .filter(function (c, idx, arr) { return !(c === '' && (idx === 0 || idx === arr.length - 1)); });
        var tableHtml = '<table><thead><tr>';
        headerCells.forEach(function (c) {
          tableHtml += '<th>' + renderInline(c) + '</th>';
        });
        tableHtml += '</tr></thead><tbody>';
        i += 2; // 跳过表头和分隔行
        while (i < lines.length && lines[i].indexOf('|') !== -1 && lines[i].trim() !== '') {
          var cells = lines[i].split('|').map(function (c) { return c.trim(); })
            .filter(function (c, idx, arr) { return !(c === '' && (idx === 0 || idx === arr.length - 1)); });
          tableHtml += '<tr>';
          cells.forEach(function (c) {
            tableHtml += '<td>' + renderInline(c) + '</td>';
          });
          tableHtml += '</tr>';
          i++;
        }
        tableHtml += '</tbody></table>';
        html.push(tableHtml);
        continue;
      }

      // 普通段落(合并连续非空行)
      var paraLines = [];
      while (i < lines.length && lines[i].trim() !== '' &&
             !/^(#{1,6}\s|>\s?|\s*[-*+]\s+|\s*\d+\.\s+)/.test(lines[i]) &&
             !/^\u0000CODEBLOCK\d+\u0000$/.test(lines[i])) {
        paraLines.push(lines[i]);
        i++;
      }
      if (paraLines.length > 0) {
        html.push('<p>' + renderInline(paraLines.join('<br>')) + '</p>');
      } else {
        i++; // 防御:避免死循环
      }
    }

    return html.join('\n');
  }

  /**
   * 绑定代码块复制按钮事件(事件委托,容器级绑定一次即可)
   * @param {HTMLElement} container 消息容器
   */
  function bindCopyButtons(container) {
    container.addEventListener('click', function (e) {
      var btn = e.target.closest('.code-copy-btn');
      if (!btn) return;
      var codeEl = btn.closest('.code-block').querySelector('pre code');
      if (!codeEl) return;
      var raw = codeEl.getAttribute('data-raw') || codeEl.textContent;
      // 还原转义
      var textarea = document.createElement('textarea');
      textarea.innerHTML = raw;
      var codeText = textarea.value;

      function done(ok) {
        btn.textContent = ok ? '已复制' : '复制失败';
        setTimeout(function () { btn.textContent = '复制'; }, 1500);
      }

      if (navigator.clipboard && navigator.clipboard.writeText) {
        navigator.clipboard.writeText(codeText).then(function () { done(true); }, function () { fallbackCopy(); });
      } else {
        fallbackCopy();
      }

      function fallbackCopy() {
        var ta = document.createElement('textarea');
        ta.value = codeText;
        ta.style.position = 'fixed';
        ta.style.opacity = '0';
        document.body.appendChild(ta);
        ta.select();
        try {
          done(document.execCommand('copy'));
        } catch (err) {
          done(false);
        }
        document.body.removeChild(ta);
      }
    });
  }

  global.MarkdownRenderer = {
    render: render,
    bindCopyButtons: bindCopyButtons
  };
})(window);
