(function () {
  "use strict";
  // This page keeps its pixels, and X-Plane stretches them to the window. "wide" and "high" are
  // what the window really shows, in X-Plane's units: laid out for that, ours comes out right.
  var page = document.querySelector("iframe"), given = location.search.slice(1).split(","), size = [+given[0], +given[1]];
  page.src = "index.html?" + given.slice(2).join("&") + "#outside";
  function fit(wide, high) {
    size = [wide || innerWidth, high || innerHeight];
    page.style.width = size[0] + "px";
    page.style.height = size[1] + "px";
    page.style.transform = "scale(" + innerWidth / size[0] + "," + innerHeight / size[1] + ")";
  }
  window.fit = fit;                        // the plugin calls it
  addEventListener("resize", function () { fit(size[0], size[1]); });
  fit(size[0], size[1]);
}());
