(function() {
    var originalCall = Module.cwrap;
    Module.cwrap = function(ident, returnType, argTypes, opts) {
        var func = originalCall.call(this, ident, returnType, argTypes, opts);
        return function() {
            try {
                return func.apply(this, arguments);
            } catch (e) {
                console.error('WASM call error:', e);
                throw e;
            }
        };
    };
})();

if (typeof module !== 'undefined' && module.exports) {
    module.exports = Module;
}