export const Page = ({ children, className = "" }) => {
  return (
    <main className={`relative min-h-svh flex px-4 pt-6 pb-8 justify-center bg-ground ${className} `}>{children}</main>
  );
};
