import js from "@eslint/js";
import globals from "globals";
import unsanitized from "eslint-plugin-no-unsanitized";

// The page is plain scripts for the browser inside X-Plane: no modules, no build step.
export default [
  { ignores: ["build/", "node_modules/"] },
  js.configs.recommended,
  {
    files: ["com.checkdeck.efb/*.js"],
    linterOptions: { reportUnusedDisableDirectives: "error" },
    languageOptions: {
      sourceType: "script",
      ecmaVersion: 2018,
      globals: { ...globals.browser, xplane: "readonly", CheckDeck: "writable", CheckDeckEditor: "writable" }
    },
    plugins: { "no-unsanitized": unsanitized },
    rules: {
      // A checklist is somebody else's text: it only goes into the page as
      // text. paint() in app.js is the one exception, for our own drawings.
      "no-unsanitized/property": "error",
      "no-unsanitized/method": "error",
      "no-eval": "error",
      "no-implied-eval": "error",
      "no-new-func": "error",
      "no-script-url": "error",
      "strict": ["error", "function"],
      "eqeqeq": "error",
      "no-redeclare": ["error", { builtinGlobals: false }],
      "no-unused-vars": ["error", { varsIgnorePattern: "^CheckDeck", caughtErrors: "none" }],
      "no-shadow": "off"
    }
  }
];
