"""Julien's Python duel: same algorithms, exact data, same repetitions."""
import math
import time

def run_bench(name, func, repeats, *args):
    t0 = time.perf_counter()
    result = None
    for _ in range(repeats):
        result = func(*args)
    elapsed = (time.perf_counter() - t0) * 1000
    print(f"{name:<22} | x{repeats:<7} | résultat = {str(result):<15} | temps = {elapsed:>8.2f} ms")

def is_prime(n):
    if n < 2:
        return False
    if n == 2:
        return True
    if n % 2 == 0:
        return False
    for i in range(3, math.isqrt(n) + 1, 2):
        if n % i == 0:
            return False
    return True

def remove_duplicates(items):
    return list(dict.fromkeys(items))

def second_smallest(nums):
    uniques = sorted(set(nums))
    return uniques[1] if len(uniques) >= 2 else None

def countdown_even(n):
    total = 0
    start = n if n % 2 == 0 else n - 1
    for i in range(start, -1, -2):
        total += i
    return total

def count_vowels(text):
    vowels = set("aeiouyAEIOUY")
    return sum(1 for c in text if c in vowels)

def second_largest(nums):
    uniques = sorted(set(nums), reverse=True)
    return uniques[1] if len(uniques) >= 2 else None

if __name__ == "__main__":
    sample_list = [10, 5, 20, 20, 8, 15, 2, 2, 99, 42, 10, 5, 1, 100, 7]
    sample_text = "Lumino 2.6 vs Python 3.15 — duel de vitesse !" * 10
    start = time.perf_counter()
    run_bench("is_prime(104729)", is_prime, 50_000, 104729)
    run_bench("remove_duplicates", remove_duplicates, 100_000, sample_list)
    run_bench("second_smallest", second_smallest, 100_000, sample_list)
    run_bench("countdown_even(1000)", countdown_even, 10_000, 1000)
    run_bench("count_vowels", count_vowels, 10_000, sample_text)
    run_bench("second_largest", second_largest, 100_000, sample_list)
    print(f"Temps total            | {(time.perf_counter()-start)*1000:>8.2f} ms")
