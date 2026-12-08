"use strict";
(function () {
  const selector = document.getElementById("example");
  const editor = document.getElementById("code");
  const filename = document.getElementById("filename");
  const feedback = document.getElementById("feedback");
  const examples = {
    hello: "hello.lmno",
    math: "numbers.lmno",
    loop: "loop.lmno",
    rescon: "rescon.lmno",
    guess: "guess.lmno"
  };
  function sample(name) {
    const node = document.getElementById("source-" + name);
    return node ? node.textContent.replace(/^\n|\n$/g, "") + "\n" : "";
  }
  function notify(message) {
    feedback.textContent = message;
  }
  function choose(name) {
    if (!Object.prototype.hasOwnProperty.call(examples, name)) return;
    filename.textContent = examples[name];
    editor.value = sample(name);
    notify("Exemple chargé. Modifie le code puis copie-le ou télécharge-le.");
  }
  selector.addEventListener("change", function () { choose(selector.value); });
  document.getElementById("reset").addEventListener("click", function () {
    choose(selector.value);
  });
  document.getElementById("copy").addEventListener("click", async function () {
    try {
      if (!navigator.clipboard || !navigator.clipboard.writeText) {
        throw new Error("Clipboard API unavailable");
      }
      await navigator.clipboard.writeText(editor.value);
      notify("Code copié dans le presse-papiers.");
    } catch (error) {
      editor.focus();
      editor.select();
      notify("Copie automatique indisponible : utilise Ctrl+C pour copier la sélection.");
    }
  });
  document.getElementById("download").addEventListener("click", function () {
    const blob = new Blob([editor.value], {type: "text/plain;charset=utf-8"});
    const url = URL.createObjectURL(blob);
    const anchor = document.createElement("a");
    anchor.href = url;
    anchor.download = examples[selector.value] || "program.lmno";
    document.body.appendChild(anchor);
    anchor.click();
    anchor.remove();
    URL.revokeObjectURL(url);
    notify("Téléchargement demandé. Exécute ensuite ce fichier avec Lumino sur ton ordinateur.");
  });
  editor.addEventListener("keydown", function (event) {
    if (event.key === "Tab") {
      event.preventDefault();
      const start = editor.selectionStart;
      const end = editor.selectionEnd;
      editor.setRangeText("    ", start, end, "end");
    }
  });
  choose("hello");
})();
